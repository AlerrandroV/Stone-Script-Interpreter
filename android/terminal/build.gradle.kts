// Termux's terminal, without changes: the emulator and the view that shows it.
// Both are under the Apache License 2.0. ../app downloads the code and
// compiles the part in C.
plugins {
    id("com.android.library")
}

val source = rootDir.resolve("app/build/termux")

android {
    namespace = "com.termux.view"
    compileSdk = 36

    defaultConfig {
        minSdk = 24
    }

    sourceSets["main"].java.directories.addAll(listOf("terminal-emulator", "terminal-view").map { "$source/$it/src/main/java" })
    sourceSets["main"].res.directories.add("$source/terminal-view/src/main/res")
}

dependencies {
    implementation("androidx.annotation:annotation:1.9.1")
}

tasks.named("preBuild") { dependsOn(":app:fetchTermux") }
