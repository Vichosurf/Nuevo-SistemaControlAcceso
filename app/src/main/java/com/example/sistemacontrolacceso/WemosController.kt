package com.example.sistemacontrolacceso

import android.os.Handler
import android.os.Looper
import com.google.firebase.auth.FirebaseAuth
import com.google.firebase.database.DataSnapshot
import com.google.firebase.database.DatabaseError
import com.google.firebase.database.FirebaseDatabase
import com.google.firebase.database.ValueEventListener
import org.json.JSONObject
import java.net.HttpURLConnection
import java.net.URL
import java.security.MessageDigest
import java.util.Locale
import java.util.concurrent.atomic.AtomicBoolean
import kotlin.concurrent.thread

data class WemosEstado(
    val ip: String,
    val abierta: Boolean,
    val barrera: String,
    val modo: String = "manual",
    val motivo: String = "http_poll",
    val luz: Int = -1,
    val distancia: Int = -1,
    val totalEventos: Int = 0
)

/**
 * Control dual para el WeMos:
 * - HTTP local como primera opcion, sin depender de Internet.
 * - Firebase RTDB como respaldo cloud y canal de telemetria.
 */
class WemosController {

    private fun databaseOrNull(): FirebaseDatabase? {
        val url = BuildConfig.FIREBASE_DATABASE_URL.trim()
        if (url.isBlank()) return null
        return try {
            FirebaseDatabase.getInstance(url)
        } catch (_: Exception) {
            null
        }
    }

    private fun withFirebaseAuth(onReady: (Boolean) -> Unit) {
        try {
            val auth = FirebaseAuth.getInstance()
            if (auth.currentUser != null) {
                onReady(true)
            } else {
                auth.signInAnonymously()
                    .addOnSuccessListener { onReady(true) }
                    .addOnFailureListener { onReady(false) }
            }
        } catch (_: Exception) {
            onReady(false)
        }
    }

    fun consultarEstado(
        ipWemos: String,
        onResultado: (Boolean, WemosEstado?, String) -> Unit
    ) {
        thread(name = "WemosHTTPStatus") {
            val local = consultarEstadoHttp(ipWemos)
            if (local != null) {
                onResultado(true, local, "WeMos conectado por HTTP local")
            } else {
                consultarEstadoFirebase(ipWemos, onResultado)
            }
        }
    }

    private fun consultarEstadoHttp(ipWemos: String): WemosEstado? {
        var conexion: HttpURLConnection? = null
        return try {
            val host = normalizarHost(ipWemos)
            conexion = (URL("http://$host/estado").openConnection() as HttpURLConnection).apply {
                requestMethod = "GET"
                connectTimeout = 1800
                readTimeout = 1800
                useCaches = false
                setRequestProperty("Accept", "application/json")
            }

            if (conexion.responseCode !in 200..299) return null

            val texto = conexion.inputStream.bufferedReader().use { it.readText() }
            val json = JSONObject(texto)
            val barrera = json.optString("barrera", "desconocida")

            WemosEstado(
                ip = json.optString("ip", host),
                abierta = json.optBoolean("abierta", barrera.equals("abierta", true)),
                barrera = barrera,
                modo = json.optString("modo", "manual"),
                motivo = json.optString("motivo", "consulta_http"),
                luz = json.optInt("luz", -1),
                distancia = json.optInt("distancia", -1),
                totalEventos = json.optInt("totalEventos", 0)
            )
        } catch (_: Exception) {
            null
        } finally {
            conexion?.disconnect()
        }
    }

    private fun consultarEstadoFirebase(
        ipWemos: String,
        onResultado: (Boolean, WemosEstado?, String) -> Unit
    ) {
        val db = databaseOrNull()
        if (db == null) {
            onResultado(false, null, "WeMos sin respuesta HTTP y Firebase RTDB no esta configurado.")
            return
        }

        withFirebaseAuth { authenticated ->
            if (!authenticated) {
                onResultado(false, null, "No se pudo autenticar con Firebase para consultar el WeMos.")
                return@withFirebaseAuth
            }

            db.getReference("acceso").get()
                .addOnSuccessListener { access ->
                    db.getReference("sensores").get()
                        .addOnSuccessListener { sensors ->
                            val timestampAcceso = access.child("actualizadoEn").getValue(Long::class.javaObjectType) ?: 0L
                            val timestampSensores = sensors.child("actualizadoEn").getValue(Long::class.javaObjectType) ?: 0L
                            val ultimoLatido = maxOf(timestampAcceso, timestampSensores)
                            val edadLatido = System.currentTimeMillis() - ultimoLatido
                            val latidoVigente = ultimoLatido >= 1_700_000_000_000L &&
                                edadLatido in 0L..15_000L

                            if (!latidoVigente) {
                                onResultado(false, null, "Firebase no tiene un latido reciente del WeMos; dispositivo desconectado o sin hora sincronizada.")
                                return@addOnSuccessListener
                            }

                            val open = access.child("barreraAbierta").getValue(Boolean::class.javaObjectType) ?: false
                            val barrier = access.child("barrera").getValue(String::class.java)
                                ?: if (open) "abierta" else "cerrada"

                            val estado = WemosEstado(
                                ip = access.child("ip").getValue(String::class.java)
                                    ?: sensors.child("ip").getValue(String::class.java)
                                    ?: ipWemos,
                                abierta = barrier.equals("abierta", true),
                                barrera = barrier,
                                modo = access.child("modo").getValue(String::class.java) ?: "manual",
                                motivo = access.child("motivo").getValue(String::class.java) ?: "firebase_rtdb",
                                luz = sensors.child("luz").getValue(Long::class.javaObjectType)?.toInt() ?: -1,
                                distancia = sensors.child("distancia").getValue(Long::class.javaObjectType)?.toInt() ?: -1,
                                totalEventos = 0
                            )
                            onResultado(true, estado, "WeMos conectado mediante Firebase RTDB")
                        }
                        .addOnFailureListener {
                            onResultado(false, null, "Firebase no pudo leer /sensores: ${it.localizedMessage}")
                        }
                }
                .addOnFailureListener {
                    onResultado(false, null, "Firebase no pudo leer /acceso: ${it.localizedMessage}")
                }
        }
    }

    fun enviarComando(
        ipWemos: String,
        accion: String,
        onResultado: (Boolean, String) -> Unit
    ) {
        val comando = when (accion.lowercase(Locale.ROOT)) {
            "abrir" -> "ABRIR"
            "cerrar" -> "CERRAR"
            "auto", "automatico" -> "AUTO"
            "estado" -> {
                consultarEstado(ipWemos) { ok, estado, mensaje ->
                    if (ok && estado != null) {
                        onResultado(
                            true,
                            "Barrera: ${estado.barrera.uppercase(Locale.ROOT)} | " +
                                "Distancia: ${estado.distancia} cm | Brillo LDR: ${estado.luz}/850 | $mensaje"
                        )
                    } else {
                        onResultado(false, mensaje)
                    }
                }
                return
            }
            else -> {
                onResultado(false, "Comando no reconocido: $accion")
                return
            }
        }

        // Primero intenta el enlace directo. Es el mas rapido y funciona sin Internet.
        enviarHttp(ipWemos, comando) { localOk, localMessage ->
            if (localOk) {
                // El control local es inmediato; tambien refleja la orden en RTDB
                // cuando existe Internet para mantener el estado cloud sincronizado.
                publicarComandoFirebaseEnSegundoPlano(comando)
                onResultado(true, localMessage)
            } else {
                // Si el enlace local no esta disponible, intenta el puente RTDB.
                enviarFirebase(ipWemos, comando, localMessage, onResultado)
            }
        }
    }

    private fun publicarComandoFirebaseEnSegundoPlano(comando: String) {
        val db = databaseOrNull() ?: return
        withFirebaseAuth { authenticated ->
            if (!authenticated) return@withFirebaseAuth

            val seq = System.currentTimeMillis()
            val timestamp = seq
            val payload = ""
            val data = mapOf(
                "seq" to seq,
                "comando" to comando,
                "payload" to payload,
                "timestamp" to timestamp,
                "checksum" to checksumComando(seq, comando, payload, timestamp)
            )
            db.getReference("comandos/ultimo").setValue(data)
        }
    }

    private fun enviarFirebase(
        ipWemos: String,
        comando: String,
        errorHttp: String,
        onResultado: (Boolean, String) -> Unit
    ) {
        val db = databaseOrNull()
        if (db == null) {
            onResultado(false, "$errorHttp. Configure firebase_database_url para habilitar RTDB.")
            return
        }

        withFirebaseAuth { authenticated ->
            if (!authenticated) {
                onResultado(false, "$errorHttp. No se pudo autenticar en Firebase.")
                return@withFirebaseAuth
            }

            val seq = System.currentTimeMillis()
            val timestamp = seq
            val payload = ""
            val checksum = checksumComando(seq, comando, payload, timestamp)

            val commandData = mapOf(
                "seq" to seq,
                "comando" to comando,
                "payload" to payload,
                "timestamp" to timestamp,
                "checksum" to checksum
            )

            db.getReference("comandos/ultimo").setValue(commandData)
                .addOnSuccessListener {
                    esperarConfirmacionFirebase(db, seq, comando, onResultado)
                }
                .addOnFailureListener {
                    onResultado(false, "$errorHttp. Firebase rechazo el comando: ${it.localizedMessage}")
                }
        }
    }

    private fun esperarConfirmacionFirebase(
        db: FirebaseDatabase,
        seq: Long,
        comando: String,
        onResultado: (Boolean, String) -> Unit
    ) {
        val ref = db.getReference("acceso/secuenciaComandoConfirmada")
        val handler = Handler(Looper.getMainLooper())
        val terminado = AtomicBoolean(false)

        lateinit var timeout: Runnable
        val listener = object : ValueEventListener {
            override fun onDataChange(snapshot: DataSnapshot) {
                val confirmado = snapshot.getValue(Long::class.javaObjectType) ?: 0L
                if (confirmado >= seq && terminado.compareAndSet(false, true)) {
                    handler.removeCallbacks(timeout)
                    ref.removeEventListener(this)
                    onResultado(true, "Comando $comando confirmado por el WeMos mediante Firebase.")
                }
            }

            override fun onCancelled(error: DatabaseError) {
                if (terminado.compareAndSet(false, true)) {
                    handler.removeCallbacks(timeout)
                    ref.removeEventListener(this)
                    onResultado(false, "Comando enviado a Firebase, pero no se pudo leer la confirmacion: ${error.message}")
                }
            }
        }

        timeout = Runnable {
            if (terminado.compareAndSet(false, true)) {
                ref.removeEventListener(listener)
                onResultado(false, "Comando enviado a Firebase, pero el WeMos no confirmo su ejecucion en 8 segundos.")
            }
        }

        ref.addValueEventListener(listener)
        handler.postDelayed(timeout, 8000)
    }

    private fun enviarHttp(
        ipWemos: String,
        comando: String,
        onResultado: (Boolean, String) -> Unit
    ) {
        thread(name = "WemosHTTPCommand") {
            var conexion: HttpURLConnection? = null
            try {
                val host = normalizarHost(ipWemos)
                val ruta = when (comando) {
                    "ABRIR" -> "abrir"
                    "CERRAR" -> "cerrar"
                    "AUTO" -> "auto"
                    else -> error("Comando HTTP no soportado: $comando")
                }
                conexion = (URL("http://$host/$ruta").openConnection() as HttpURLConnection).apply {
                    requestMethod = "GET"
                    connectTimeout = 3000
                    readTimeout = 3000
                    useCaches = false
                    setRequestProperty("Accept", "application/json")
                }

                val codigo = conexion.responseCode
                val texto = if (codigo in 200..299) {
                    conexion.inputStream.bufferedReader().use { it.readText() }
                } else {
                    conexion.errorStream?.bufferedReader()?.use { it.readText() }.orEmpty()
                }

                if (codigo in 200..299) {
                    val json = JSONObject(texto)
                    val barrera = json.optString("barrera", "desconocida")
                    val luz = json.optInt("luz", -1)
                    val distancia = json.optInt("distancia", -1)

                    onResultado(
                        true,
                        "Comando $comando ejecutado por HTTP local. " +
                            "Barrera: ${barrera.uppercase(Locale.ROOT)} | " +
                            "Distancia: $distancia cm | Brillo LDR: $luz/850"
                    )
                } else {
                    onResultado(false, "Error HTTP $codigo: $texto")
                }
            } catch (error: Exception) {
                onResultado(false, "Sin respuesta HTTP del WeMos: ${error.localizedMessage ?: "error desconocido"}")
            } finally {
                conexion?.disconnect()
            }
        }
    }

    private fun normalizarHost(ipWemos: String): String {
        val host = ipWemos.trim()
            .removePrefix("http://")
            .removePrefix("https://")
            .trimEnd('/')
        require(host.isNotBlank()) { "Ingrese la dirección IP del WeMos" }
        return host
    }

    private fun checksumComando(
        seq: Long,
        comando: String,
        payload: String,
        timestamp: Long
    ): String {
        return generarSHA256("$seq|$comando|$payload|$timestamp")
            .take(8)
            .uppercase(Locale.ROOT)
    }

    fun generarSHA256(datos: String): String {
        val bytes = MessageDigest.getInstance("SHA-256")
            .digest(datos.toByteArray(Charsets.UTF_8))
        return bytes.joinToString("") { "%02x".format(it) }
    }
}
