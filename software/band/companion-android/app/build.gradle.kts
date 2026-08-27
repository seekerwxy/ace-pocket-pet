plugins {
    id("com.android.application")
}

android {
    namespace = "com.pocketpet.band"
    // applicationId 必须与手环快应用 manifest 的 package 一致（interconnect 要求包名+签名一致）
    compileSdk = 37

    defaultConfig {
        applicationId = "com.pocketpet.band"
        minSdk = 26
        targetSdk = 37
        versionCode = 5
        versionName = "1.1.0"
    }

    // 签名必须与手环快应用 rpk 一致（interconnect 要求签名匹配）。
    // pocketpet.jks 由 aiotpack 的 rpk 签名 pem 转换而来（tools/PemToJks.java）。
    signingConfigs {
        create("pocketpet") {
            storeFile = file("../tools/pocketpet.jks")
            storePassword = "123456"
            keyAlias = "pocketpet"
            keyPassword = "123456"
        }
    }

    buildTypes {
        debug {
            signingConfig = signingConfigs.getByName("pocketpet")
        }
        release {
            signingConfig = signingConfigs.getByName("pocketpet")
            isMinifyEnabled = false
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

dependencies {
    implementation("androidx.core:core:1.13.1")
    // 消息 JSON 解析 + HTTP（与 HyperbiliInterconnect 相同的协议栈）
    implementation("com.google.code.gson:gson:2.11.0")
    implementation("com.squareup.okhttp3:okhttp:4.12.0")
    // 小米可穿戴 SDK（interconnect 通道：NodeApi/AuthApi/MessageApi）
    implementation(fileTree(mapOf("dir" to "libs", "include" to listOf("*.jar", "*.aar"))))
}
