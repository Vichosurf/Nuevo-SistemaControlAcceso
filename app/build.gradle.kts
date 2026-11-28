import java.util.Properties

val firebaseProperties = Properties().apply {
    val file = rootProject.file("firebase.properties")
    if (file.exists()) {
        file.inputStream().use { load(it) }
    }
}

val firebaseDatabaseUrl = firebaseProperties.getProperty(
    "firebase_database_url",
    "https://sistemacontrolacceso-ec360-default-rtdb.firebaseio.com/"
).trim()
val googleWebClientId = firebaseProperties.getProperty("google_web_client_id", "").trim()
val escapedDatabaseUrl = firebaseDatabaseUrl.replace("\\", "\\\\").replace("\"", "\\\"")
val escapedWebClientId = googleWebClientId.replace("\\", "\\\\").replace("\"", "\\\"")

plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.android)
    alias(libs.plugins.google.services) apply false
    alias(libs.plugins.firebase.crashlytics) apply false
}

// Permite compilar sin publicar google-services.json.
// Cuando app/google-services.json existe localmente, activa los plugins Firebase.
if (file("google-services.json").exists()) {
    apply(plugin = "com.google.gms.google-services")
    apply(plugin = "com.google.firebase.crashlytics")
}

android {
    namespace = "com.example.sistemacontrolacceso"
    compileSdk = 36

    defaultConfig {
        applicationId = "com.example.sistemacontrolacceso"
        minSdk = 24
        targetSdk = 35
        versionCode = 3
        versionName = "1.2"
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
        buildConfigField("String", "GOOGLE_WEB_CLIENT_ID", "\"$escapedWebClientId\"")
        buildConfigField("String", "FIREBASE_DATABASE_URL", "\"$escapedDatabaseUrl\"")
    }

    buildFeatures {
        buildConfig = true
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    buildTypes {
        release {
            isMinifyEnabled = false
            proguardFiles(
                getDefaultProguardFile("proguard-android-optimize.txt"),
                "proguard-rules.pro"
            )
        }
    }

    testOptions {
        unitTests.isReturnDefaultValues = true
    }
}

kotlin {
    jvmToolchain(17)
}

dependencies {
    implementation(libs.androidx.activity.ktx)
    implementation(libs.androidx.appcompat)
    implementation(libs.androidx.constraintlayout)
    implementation(libs.androidx.core.ktx)
    implementation(libs.material)

    implementation(platform(libs.firebase.bom))
    implementation(libs.firebase.auth)
    implementation(libs.firebase.firestore)
    implementation(libs.firebase.database)
    implementation(libs.firebase.crashlytics)
    implementation(libs.play.services.auth)

    testImplementation(libs.junit)
    androidTestImplementation(libs.androidx.espresso.core)
    androidTestImplementation(libs.androidx.junit)
}
