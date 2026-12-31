import java.util.Properties

plugins { id("com.android.application") }

// Chave da Play Store: crie android/keystore.properties (fora do Git) com
// storeFile, storePassword, keyAlias e keyPassword. Sem ele, assina com a chave de teste.
val keys = Properties().apply {
    val f = rootProject.file("keystore.properties")
    if (f.exists()) f.inputStream().use { load(it) }
}

android {
    namespace = "com.paoebyte.lillyflip"
    compileSdk { version = release(37) { minorApiLevel = 2 } }
    buildToolsVersion = "36.0.0"
    ndkVersion = "30.0.16248370"

    defaultConfig {
        applicationId = "com.paoebyte.lillyflip"
        minSdk = 24
        targetSdk = 36
        versionCode = 10
        versionName = "1.2.1"
        ndk { abiFilters += listOf("arm64-v8a", "armeabi-v7a", "x86_64") }
    }
    externalNativeBuild { cmake { path = file("src/main/cpp/CMakeLists.txt"); version = "4.2.1" } }
    signingConfigs {
        if (keys.isNotEmpty()) create("play") {
            storeFile = rootProject.file(keys.getProperty("storeFile"))
            storePassword = keys.getProperty("storePassword")
            keyAlias = keys.getProperty("keyAlias")
            keyPassword = keys.getProperty("keyPassword")
        }
    }
    buildTypes {
        release {
            isMinifyEnabled = false
            signingConfig = signingConfigs.getByName(if (keys.isNotEmpty()) "play" else "debug")
        }
    }
    compileOptions { sourceCompatibility = JavaVersion.VERSION_17; targetCompatibility = JavaVersion.VERSION_17 }
}

dependencies { implementation("com.google.android.gms:play-services-games-v2:22.1.0") }
