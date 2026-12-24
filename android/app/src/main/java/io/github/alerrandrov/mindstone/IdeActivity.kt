package io.github.alerrandrov.mindstone

import android.os.Bundle
import androidx.appcompat.app.AppCompatActivity
import com.google.android.material.color.DynamicColors

/**
 * A screen of the IDE: Material 3, with the wallpaper's colors on Android
 * 12+. The running game is not one of these.
 */
open class IdeActivity : AppCompatActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        DynamicColors.applyToActivityIfAvailable(this)
        super.onCreate(savedInstanceState)
    }
}
