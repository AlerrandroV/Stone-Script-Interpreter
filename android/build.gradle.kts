plugins {
    id("com.android.application") version "9.5.3" apply false
    id("com.android.library") version "9.5.3" apply false
}

// AGP's built-in Kotlin brings the Kotlin Gradle plugin 2.2.10, which uses an
// API Gradle 9 deprecates (Configuration.setVisible). A newer one replaces it.
buildscript {
    repositories {
        google()
        mavenCentral()
    }
    dependencies {
        classpath("org.jetbrains.kotlin:kotlin-gradle-plugin:2.4.21")
    }
}
