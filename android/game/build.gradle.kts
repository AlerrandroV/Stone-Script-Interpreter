import com.android.build.api.artifact.SingleArtifact

// The app that `mindstone build` turns into games: only the player (see
// ../player). The IDE carries it in its assets; nobody installs it as it is,
// so it is not signed.
plugins {
    id("com.android.application")
}

val ciVersionCode = System.getenv("MINDSTONE_VERSION_CODE")?.toIntOrNull()
val baseVersionName = Regex("""project\(mindstone VERSION ([\d.]+)""")
    .find(rootDir.resolve("../CMakeLists.txt").readText())!!.groupValues[1]

android {
    namespace = "io.github.alerrandrov.mindstone"
    compileSdk = 36

    sourceSets["main"].kotlin.directories.add("../player/java")
    sourceSets["main"].res.directories.add("../player/res")

    defaultConfig {
        // Every game gets its own. This one is never installed.
        applicationId = "io.github.mindstone.game"
        minSdk = 24
        targetSdk = 36
        versionCode = ciVersionCode ?: 1
        versionName = if (ciVersionCode != null) "$baseVersionName.$ciVersionCode" else baseVersionName
        externalNativeBuild {
            cmake {
                arguments += listOf("-DANDROID_STL=c++_static", "-DCMAKE_BUILD_TYPE=RelWithDebInfo")
            }
        }
    }

    buildTypes {
        all {
            isMinifyEnabled = true
            isShrinkResources = true
            signingConfig = null
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro")
        }
        release {
            // Phones. x86 is only emulators and a few old tablets, and each processor costs 0.4 MB.
            ndk { abiFilters += listOf("arm64-v8a", "armeabi-v7a") }
        }
        debug {
            // The workflow's emulators.
            ndk { abiFilters += listOf("arm64-v8a", "armeabi-v7a", "x86_64") }
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    packaging {
        // Compressed: half the download. Android unpacks them when it installs the game.
        jniLibs.useLegacyPackaging = true
        // Only for Kotlin's reflection and debuggers.
        resources.excludes += listOf("kotlin/**", "DebugProbesKt.bin", "META-INF/*.version", "META-INF/*.kotlin_module")
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
        }
    }
}

// For :app, one for each build type.
androidComponents {
    onVariants { variant ->
        val name = variant.name.replaceFirstChar { it.uppercase() }
        configurations.consumable("gameBase$name")
        artifacts.add("gameBase$name", variant.artifacts.get(SingleArtifact.APK))
    }
}
