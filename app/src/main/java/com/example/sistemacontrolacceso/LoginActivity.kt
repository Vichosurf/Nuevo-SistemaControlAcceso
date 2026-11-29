package com.example.sistemacontrolacceso

import android.content.Intent
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.View
import android.widget.Button
import android.widget.EditText
import android.widget.TextView
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AlertDialog
import androidx.appcompat.app.AppCompatActivity
import com.google.android.gms.auth.api.signin.GoogleSignIn
import com.google.android.gms.auth.api.signin.GoogleSignInOptions
import com.google.android.gms.common.api.ApiException
import com.google.firebase.auth.FirebaseAuth
import com.google.firebase.auth.GoogleAuthProvider
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

/**
 * Pantalla de Login con autenticación local y Google Sign-In,
 * Registro de Nuevas Cuentas, reloj en tiempo real y seguridad ISO/IEC 27001.
 */
class LoginActivity : AppCompatActivity() {

    private lateinit var etUsername: EditText
    private lateinit var etPassword: EditText
    private lateinit var btnLogin: Button
    private lateinit var btnGoogleLogin: Button
    private lateinit var btnRegisterAccount: Button
    private lateinit var btnSettingsLogin: Button
    private lateinit var btnAboutApp: Button
    private lateinit var tvLoginError: TextView
    private lateinit var tvLoginClock: TextView

    private val clockHandler = Handler(Looper.getMainLooper())
    private val clockRunnable = object : Runnable {
        override fun run() {
            if (!isFinishing && !isDestroyed && ::tvLoginClock.isInitialized) {
                val sdf = SimpleDateFormat("HH:mm:ss | dd/MM/yyyy", Locale.getDefault())
                tvLoginClock.text = sdf.format(Date())
                clockHandler.postDelayed(this, 1000)
            }
        }
    }

    private val signInLauncher = registerForActivityResult(ActivityResultContracts.StartActivityForResult()) { result ->
        try {
            val task = GoogleSignIn.getSignedInAccountFromIntent(result.data)
            val account = task.getResult(ApiException::class.java)
            val token = account?.idToken
            if (token.isNullOrBlank()) {
                mostrarError("Google no entregó un ID token. Revisa el OAuth Client ID Web y el SHA-1 en Firebase.")
                return@registerForActivityResult
            }
            val credential = GoogleAuthProvider.getCredential(token, null as String?)
            FirebaseAuth.getInstance().signInWithCredential(credential)
                .addOnSuccessListener { auth ->
                    val user = auth.user
                    if (user == null) {
                        mostrarError("Firebase no devolvió un usuario autenticado.")
                    } else {
                        val displayName = user.displayName ?: user.email ?: "Usuario Google"
                        abrirMainActivity(displayName)
                    }
                }
                .addOnFailureListener {
                    mostrarError("Falló la autenticación Firebase: ${it.localizedMessage}")
                }
        } catch (error: ApiException) {
            mostrarError("No se pudo iniciar sesión con Google (código ${error.statusCode}).")
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        SettingsManager.applyLocale(this)

        enableEdgeToEdge()
        setContentView(R.layout.activity_login)

        val root = findViewById<View>(R.id.loginRoot)
        SettingsManager.applyBackgroundTheme(this, root, isLoginScreen = true)

        etUsername = findViewById(R.id.etUsername)
        etPassword = findViewById(R.id.etPassword)
        btnLogin = findViewById(R.id.btnLogin)
        btnGoogleLogin = findViewById(R.id.btnGoogleLogin)
        btnRegisterAccount = findViewById(R.id.btnRegisterAccount)
        btnSettingsLogin = findViewById(R.id.btnSettingsLogin)
        btnAboutApp = findViewById(R.id.btnAboutApp)
        tvLoginError = findViewById(R.id.tvLoginError)
        tvLoginClock = findViewById(R.id.tvLoginClock)

        clockHandler.post(clockRunnable)

        btnLogin.setOnClickListener {
            procesarLogin()
        }

        btnGoogleLogin.setOnClickListener {
            iniciarGoogleSignIn()
        }

        btnRegisterAccount.setOnClickListener {
            startActivity(Intent(this, RegisterActivity::class.java))
        }

        btnSettingsLogin.setOnClickListener {
            SettingsManager.showSettingsDialog(
                activity = this,
                rootView = root,
                isLoginScreen = true,
                onSettingsChanged = { }
            )
        }

        btnAboutApp.setOnClickListener {
            mostrarDialogoAcercaDe()
        }
    }

    override fun onResume() {
        super.onResume()
        SettingsManager.applyLocale(this)
    }

    override fun onDestroy() {
        clockHandler.removeCallbacks(clockRunnable)
        super.onDestroy()
    }

    private fun procesarLogin() {
        val user = etUsername.text.toString().trim()
        val password = etPassword.text.toString().trim()

        if (user.isEmpty() || password.isEmpty()) {
            mostrarError("Por favor ingrese usuario y contraseña.")
            return
        }

        when (val result = SecurityManager.authenticate(this, user, password)) {
            is SecurityManager.AuthResult.Success -> {
                tvLoginError.visibility = View.GONE

                NotificationHelper.sendNotification(
                    context = this,
                    notificationId = 1001,
                    title = "🔐 Sesión Iniciada",
                    message = "Operador '$user' ha ingresado al Sistema Control de Acceso OT.",
                    isAlert = false
                )

                abrirMainActivity(user)
            }
            is SecurityManager.AuthResult.InvalidCredentials -> {
                mostrarError("Credenciales incorrectas. Intentos restantes antes de bloqueo: ${result.remainingAttempts}")
            }
            is SecurityManager.AuthResult.LockedOut -> {
                mostrarError("⚠️ Cuenta bloqueada por seguridad (ISO 27400). Reintente en ${result.remainingSeconds}s.")
            }
        }
    }

    private fun iniciarGoogleSignIn() {
        val id = resources.getIdentifier("default_web_client_id", "string", packageName)
        val generatedId = if (id != 0) getString(id) else ""
        val webClientId = BuildConfig.GOOGLE_WEB_CLIENT_ID.ifBlank { generatedId }

        if (webClientId.isNotBlank()) {
            val options = GoogleSignInOptions.Builder(GoogleSignInOptions.DEFAULT_SIGN_IN)
                .requestIdToken(webClientId)
                .requestEmail()
                .build()
            val client = GoogleSignIn.getClient(this, options)
            signInLauncher.launch(client.signInIntent)
        } else {
            // Abrir GoogleAuthActivity como opción por defecto si no hay Web Client ID local
            startActivity(Intent(this, GoogleAuthActivity::class.java))
        }
    }

    private fun abrirMainActivity(user: String) {
        val intent = Intent(this, MainActivity::class.java)
        intent.putExtra("OPERATOR_USER", user)
        startActivity(intent)
        finish()
    }

    private fun mostrarError(message: String) {
        tvLoginError.text = message
        tvLoginError.visibility = View.VISIBLE
    }

    private fun mostrarDialogoAcercaDe() {
        val descripcion = """
            📱 SISTEMA CONTROL DE ACCESO OT / IoT
            
            🔹 ¿De qué se trata la aplicación?
            Es una solución tecnológica integral diseñada para el control de acceso automatizado y monitoreo operacional en zonas industriales, mineras u operativas.
            
            ⚙️ Funcionalidades Principales:
            1. Monitoreo en Tiempo Real:
               - Lectura de sensor ultrasónico (distancia de aproximación).
               - Lectura de fotorresistencia LDR (nivel de luz ambiente).
            2. Control Automático y Manual de Actuadores:
               - Activación de servomotor (barrera 0° / 90°).
               - Indicación por señalización LED (Verde / Rojo).
               - Switch de anulación de emergencia (seguridad OT).
            3. Interconexión Inalámbrica:
               - Soporte para Bluetooth (HC-05/ESP32), Wi-Fi REST Sockets y Redes Mesh.
            4. Seguridad Normativa ISO 27400 / ISO/IEC 27001:
               - Almacenamiento seguro con Hash SHA-256.
               - Autenticación oficial con Cuentas de Google.
               - Prevención de ataques de fuerza bruta.
               - Registro inmutable de Auditoría OT.
        """.trimIndent()

        AlertDialog.Builder(this)
            .setTitle("ℹ️ Descripción del Sistema OT")
            .setMessage(descripcion)
            .setPositiveButton("Entendido", null)
            .show()
    }
}
