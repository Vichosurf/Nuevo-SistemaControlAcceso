package com.example.sistemacontrolacceso

import org.json.JSONObject
import java.net.HttpURLConnection
import java.net.URL
import java.security.MessageDigest
import kotlin.concurrent.thread

data class WemosEstado(
    val ip: String,
    val abierta: Boolean,
    val barrera: String,
    val modo: String = "auto",
    val motivo: String = "http_poll",
    val luz: Int = -1,
    val distancia: Int = -1,
    val totalEventos: Int = 0
)

class WemosController {

    private val apiSecret = "ClaveSecretaControlAcceso2026"

    fun consultarEstado(
        ipWemos: String,
        onResultado: (exito: Boolean, estado: WemosEstado?, mensaje: String) -> Unit
    ) {
        thread {
            try {
                val urlLimpia = ipWemos.trim().removePrefix("http://").removeSuffix("/")
                val url = URL("http://$urlLimpia/estado")
                val conexion = url.openConnection() as HttpURLConnection
                conexion.requestMethod = "GET"
                conexion.connectTimeout = 3000
                conexion.readTimeout = 3000

                val codigo = conexion.responseCode
                if (codigo == 200) {
                    val respuestaTexto = conexion.inputStream.bufferedReader().use { it.readText() }
                    val json = JSONObject(respuestaTexto)
                    val estadoBarrera = json.optString("barrera", "cerrada")
                    val luz = json.optInt("luz", -1)
                    val dist = json.optInt("distancia", -1)
                    val abierta = estadoBarrera.equals("abierta", ignoreCase = true)
                    val modo = json.optString("modo", "auto")
                    val motivo = json.optString("motivo", "consulta_http")
                    val totalEventos = json.optInt("totalEventos", 0)

                    val estadoObj = WemosEstado(
                        ip = urlLimpia,
                        abierta = abierta,
                        barrera = estadoBarrera,
                        modo = modo,
                        motivo = motivo,
                        luz = luz,
                        distancia = dist,
                        totalEventos = totalEventos
                    )
                    onResultado(true, estadoObj, "WeMos OK")
                } else {
                    onResultado(false, null, "Error HTTP: $codigo")
                }
                conexion.disconnect()
            } catch (e: Exception) {
                onResultado(false, null, "Sin conexión con WeMos (${e.localizedMessage})")
            }
        }
    }

    fun enviarComando(
        ipWemos: String,
        accion: String, // "abrir", "cerrar" o "estado"
        onResultado: (exito: Boolean, mensaje: String) -> Unit
    ) {
        thread {
            try {
                val urlLimpia = ipWemos.trim().removePrefix("http://").removeSuffix("/")
                val url = URL("http://$urlLimpia/$accion")
                val conexion = url.openConnection() as HttpURLConnection
                conexion.requestMethod = "GET"
                conexion.connectTimeout = 3000
                conexion.readTimeout = 3000

                val codigo = conexion.responseCode
                if (codigo == 200) {
                    val respuestaTexto = conexion.inputStream.bufferedReader().use { it.readText() }
                    val json = JSONObject(respuestaTexto)
                    val estadoBarrera = json.optString("barrera", accion)
                    val luz = json.optInt("luz", -1)

                    // Genera firma local de auditoría para mostrar en la app
                    val firma = generarSHA256("$estadoBarrera|$luz|$apiSecret")
                    val detalle = if (luz != -1) {
                        "Barrera: ${estadoBarrera.uppercase()} | Luz: $luz\nSHA-256: ${firma.take(16)}..."
                    } else {
                        "Barrera: ${estadoBarrera.uppercase()}\nSHA-256: ${firma.take(16)}..."
                    }
                    onResultado(true, detalle)
                } else {
                    onResultado(false, "Error HTTP: $codigo")
                }
                conexion.disconnect()
            } catch (e: Exception) {
                onResultado(false, "Sin conexión con WeMos (${e.localizedMessage})")
            }
        }
    }

    fun generarSHA256(datos: String): String {
        val bytes = MessageDigest.getInstance("SHA-256").digest(datos.toByteArray(Charsets.UTF_8))
        return bytes.joinToString("") { "%02x".format(it) }
    }
}
