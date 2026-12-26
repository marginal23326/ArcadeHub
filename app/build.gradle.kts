plugins {
    alias(libs.plugins.android.application)
}

android {
    namespace = "com.example.arcadehub"
    compileSdk {
        version = release(37)
    }

    // The whole app is native code (android.app.NativeActivity): no Java or Kotlin.
    enableKotlin = false

    defaultConfig {
        applicationId = "com.example.arcadehub"
        minSdk = 34
        targetSdk = 37
        versionCode = 2
        versionName = "2.0"

        ndk {
            // The target TV is 32-bit ARM. Add "arm64-v8a" or "x86_64" to run elsewhere.
            abiFilters += "armeabi-v7a"
        }
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
        }
    }

    signingConfigs {
        create("release") {
            storeFile = file("../release-keystore.jks")
            storePassword = System.getenv("KEYSTORE_PASSWORD") ?: "arcadehub123"
            keyAlias = "arcadehub"
            keyPassword = System.getenv("KEY_PASSWORD") ?: "arcadehub123"
        }
    }

    buildTypes {
        release {
            signingConfig = signingConfigs.getByName("release")
        }
    }
}
