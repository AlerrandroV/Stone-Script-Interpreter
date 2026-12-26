import java.io.IOException
import java.net.URI
import java.security.MessageDigest

plugins {
    id("com.android.application")
}

// The version code must grow with every release, or Android refuses the
// update. CI passes its run number; local builds use 1.
val ciVersionCode = System.getenv("MINDSTONE_VERSION_CODE")?.toIntOrNull()
val baseVersionName = Regex("""project\(mindstone VERSION ([\d.]+)""")
    .find(rootDir.resolve("../CMakeLists.txt").readText())!!.groupValues[1]

// The release key. The same key must sign every release, or the app cannot
// be updated without uninstalling it first. See android/README.md.
val releaseKeystore = System.getenv("MINDSTONE_KEYSTORE")?.takeIf { it.isNotBlank() }

// The examples from the repository ship inside the app, under assets/examples.
abstract class CopyExamples : DefaultTask() {
    @get:InputFiles
    abstract val examples: ConfigurableFileCollection

    @get:OutputDirectory
    abstract val outputDir: DirectoryProperty

    @TaskAction
    fun copy() {
        val target = outputDir.get().asFile.resolve("examples")
        target.deleteRecursively()
        target.mkdirs()
        examples.files.forEach { it.copyTo(target.resolve(it.name)) }
    }
}

val copyExamples = tasks.register<CopyExamples>("copyExamples") {
    examples.from(fileTree(rootDir.resolve("../examples")) { include("*.ss") })
}

// The base of the web pages the app makes from projects. It takes Emscripten
// to build, so the app also builds without it, and then makes only APKs.
// See android/README.md.
abstract class CopyWebRuntime : DefaultTask() {
    @get:InputFiles
    abstract val page: ConfigurableFileCollection

    @get:OutputDirectory
    abstract val outputDir: DirectoryProperty

    @TaskAction
    fun copy() {
        val target = outputDir.get().asFile.resolve("mindstone-web.html")
        target.delete()
        page.files.singleOrNull { it.isFile }?.copyTo(target)
    }
}

val chosenPage = providers.gradleProperty("mindstone.webRuntime").orNull?.let { rootDir.resolve(it) }
if (chosenPage != null && !chosenPage.isFile) throw GradleException("mindstone.webRuntime: $chosenPage não existe")

val copyWebRuntime = tasks.register<CopyWebRuntime>("copyWebRuntime") {
    page.from(chosenPage ?: rootDir.resolve("../build-web/mindstone-web.html"))
}

// The app that becomes the games, made by ../game. See src/apk.cpp.
abstract class CopyGameBase : DefaultTask() {
    @get:InputFiles
    abstract val base: ConfigurableFileCollection

    @get:OutputDirectory
    abstract val outputDir: DirectoryProperty

    @TaskAction
    fun copy() {
        val apk = base.asFileTree.files.single { it.extension == "apk" }
        apk.copyTo(outputDir.get().asFile.resolve("mindstone-game.apk"), overwrite = true)
    }
}

// libgit2, for the history of projects. It is downloaded once, here, instead
// of once for each kind of processor. The version and its hash are in
// cmake/libgit2.cmake.
abstract class FetchLibgit2 : DefaultTask() {
    @get:InputFile
    abstract val recipe: RegularFileProperty

    @get:OutputDirectory
    abstract val outputDir: DirectoryProperty

    @TaskAction
    fun fetch() {
        val text = recipe.get().asFile.readText()
        val url = Regex("URL (https://\\S+)").find(text)!!.groupValues[1]
        val hash = Regex("SHA256=([0-9a-f]{64})").find(text)!!.groupValues[1]
        val archive = temporaryDir.resolve("libgit2.tar.gz")
        for (attempt in 1..4) {
            try {
                URI(url).toURL().openStream().use { input -> archive.outputStream().use { input.copyTo(it) } }
                break
            } catch (e: IOException) {
                if (attempt == 4) throw GradleException("não foi possível baixar $url", e)
                Thread.sleep(attempt * 5_000L)
            }
        }
        val got = MessageDigest.getInstance("SHA-256").digest(archive.readBytes()).joinToString("") { "%02x".format(it) }
        if (got != hash) throw GradleException("$url: SHA-256 $got, esperado $hash")
        // By tar: one of libgit2's tests has a name that Java cannot write
        // where the system's language is not in UTF-8.
        val target = outputDir.get().asFile
        target.deleteRecursively()
        target.mkdirs()
        val tar = ProcessBuilder("tar", "-xzf", archive.path, "--strip-components=1", "--exclude=*/tests/*",
            "--exclude=*/fuzzers/*", "--exclude=*/examples/*").directory(target).inheritIO().start()
        if (tar.waitFor() != 0) throw GradleException("não foi possível extrair ${archive.name}")
    }
}

val libgit2 = layout.buildDirectory.dir("libgit2")
val fetchLibgit2 = tasks.register<FetchLibgit2>("fetchLibgit2") {
    recipe.set(rootDir.resolve("../cmake/libgit2.cmake"))
    outputDir.set(libgit2)
}
tasks.configureEach { if (name.startsWith("configureCMake")) dependsOn(fetchLibgit2) }

android {
    namespace = "io.github.alerrandrov.mindstone"
    compileSdk = 36

    // The game player, which the games made here also have: see ../game.
    sourceSets["main"].kotlin.directories.add("../player/java")
    sourceSets["main"].res.directories.add("../player/res")

    defaultConfig {
        // Never change: together with the signing key it identifies the app.
        applicationId = "io.github.alerrandrov.mindstone"
        minSdk = 24
        targetSdk = 36
        versionCode = ciVersionCode ?: 1
        versionName = if (ciVersionCode != null) "$baseVersionName.$ciVersionCode" else baseVersionName
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"

        ndk {
            abiFilters += listOf("arm64-v8a", "armeabi-v7a", "x86_64", "x86")
        }
        externalNativeBuild {
            cmake {
                arguments += listOf("-DANDROID_STL=c++_static",
                    "-DFETCHCONTENT_SOURCE_DIR_LIBGIT2=${libgit2.get().asFile.path}")
            }
        }
    }

    signingConfigs {
        if (releaseKeystore != null) {
            create("release") {
                storeFile = file(releaseKeystore)
                storePassword = System.getenv("MINDSTONE_KEYSTORE_PASSWORD")
                keyAlias = System.getenv("MINDSTONE_KEY_ALIAS")?.takeIf { it.isNotBlank() } ?: "mindstone"
                keyPassword = System.getenv("MINDSTONE_KEY_PASSWORD")?.takeIf { it.isNotBlank() }
                    ?: System.getenv("MINDSTONE_KEYSTORE_PASSWORD")
            }
        }
    }

    buildTypes {
        release {
            isMinifyEnabled = true
            isShrinkResources = true
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro")
            if (releaseKeystore != null) signingConfig = signingConfigs.getByName("release")
        }
        debug {
            // Installs next to the signed app instead of clashing with it.
            applicationIdSuffix = ".debug"
            versionNameSuffix = "-debug"
            // The interpreter is ~30x slower without optimization (-O0), too
            // slow to play with; keep debug symbols but optimize anyway.
            externalNativeBuild {
                cmake {
                    arguments += listOf("-DCMAKE_BUILD_TYPE=RelWithDebInfo")
                }
            }
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    // File names are UTF-8 on Android; make them so on the computer too.
    testOptions {
        unitTests.all { it.environment("LC_ALL", "C.UTF-8") }
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
        }
    }
}

// The app's only library: Material 3, for the IDE screens.
dependencies {
    testImplementation("junit:junit:4.13.2")
    testImplementation("org.json:json:20250517")  // Android has its own, which tests on a PC only have the names of
    implementation("com.google.android.material:material:1.14.0")
    androidTestImplementation("androidx.test:runner:1.7.0")
    androidTestImplementation("androidx.test:core:1.7.0")
    androidTestImplementation("androidx.test.ext:junit:1.3.0")
    androidTestImplementation("androidx.test.uiautomator:uiautomator:2.4.1")
}

androidComponents {
    onVariants { variant ->
        variant.sources.assets?.addGeneratedSourceDirectory(copyExamples, CopyExamples::outputDir)
        variant.sources.assets?.addGeneratedSourceDirectory(copyWebRuntime, CopyWebRuntime::outputDir)
        val name = variant.name.replaceFirstChar { it.uppercase() }
        val gameBase = configurations.dependencyScope("gameBase$name")
        val gameBaseFiles = configurations.resolvable("gameBase${name}Files") { extendsFrom(gameBase.get()) }
        dependencies.add(gameBase.name, dependencies.project(":game", "gameBase$name"))
        val copyGameBase = tasks.register<CopyGameBase>("copyGameBase$name") { base.from(gameBaseFiles) }
        variant.sources.assets?.addGeneratedSourceDirectory(copyGameBase, CopyGameBase::outputDir)
    }
}
