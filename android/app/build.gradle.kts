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

// Code that the app compiles in. It is downloaded once, here, instead of once
// for each kind of processor.
abstract class FetchSource : DefaultTask() {
    @get:Input
    abstract val url: Property<String>

    @get:Input
    abstract val sha256: Property<String>

    @get:OutputDirectory
    abstract val outputDir: DirectoryProperty

    @TaskAction
    fun fetch() {
        val archive = temporaryDir.resolve("source.tar.gz")
        for (attempt in 1..4) {
            try {
                URI(url.get()).toURL().openStream().use { input -> archive.outputStream().use { input.copyTo(it) } }
                break
            } catch (e: IOException) {
                if (attempt == 4) throw GradleException("não foi possível baixar ${url.get()}", e)
                Thread.sleep(attempt * 5_000L)
            }
        }
        val got = MessageDigest.getInstance("SHA-256").digest(archive.readBytes()).joinToString("") { "%02x".format(it) }
        if (got != sha256.get()) throw GradleException("${url.get()}: SHA-256 $got, esperado ${sha256.get()}")
        // By tar: one of libgit2's tests has a name that Java cannot write
        // where the system's language is not in UTF-8.
        val target = outputDir.get().asFile
        target.deleteRecursively()
        target.mkdirs()
        val tar = ProcessBuilder("tar", "-xzf", archive.path, "--strip-components=1", "--exclude=*/tests/*",
            "--exclude=*/fuzzers/*", "--exclude=*/examples/*").directory(target).inheritIO().start()
        if (tar.waitFor() != 0) throw GradleException("não foi possível extrair ${url.get()}")
    }
}

fun fetchSource(name: String, from: String, hash: String): Provider<Directory> {
    val target = layout.buildDirectory.dir(name)
    val task = tasks.register<FetchSource>("fetch${name.replaceFirstChar { it.uppercase() }}") {
        url.set(from)
        sha256.set(hash)
        outputDir.set(target)
    }
    tasks.configureEach { if (this.name.startsWith("configureCMake")) dependsOn(task) }
    return target
}

// For the history of projects. CMake also builds it on a PC, so the version is there.
val libgit2Recipe = rootDir.resolve("../cmake/libgit2.cmake").readText()
val libgit2 = fetchSource("libgit2", Regex("URL (https://\\S+)").find(libgit2Recipe)!!.groupValues[1],
    Regex("SHA256=([0-9a-f]{64})").find(libgit2Recipe)!!.groupValues[1])

// For the Linux of the terminal: see src/main/cpp/linux.
val proot = fetchSource("proot", "https://github.com/termux/proot/archive/refs/tags/v5.1.107.107.tar.gz",
    "ed0dbddc810ec2fab480c0f31b93aeba1623b7e7965a493245477bba9cec5696")
val talloc = fetchSource("talloc", "https://www.samba.org/ftp/talloc/talloc-2.6.0.tar.gz",
    "26e4cfaaf37ef924b453079fcc08ef5deb612caf6579b11fe29ebedd6f60d93d")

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
                    "-DFETCHCONTENT_SOURCE_DIR_LIBGIT2=${libgit2.get().asFile.path}",
                    "-DPROOT_SOURCE=${proot.get().asFile.path}", "-DTALLOC_SOURCE=${talloc.get().asFile.path}")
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

    // Unpacked when installed: proot is a program, and Android runs one only from a file.
    packaging {
        jniLibs.useLegacyPackaging = true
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
