package io.github.alerrandrov.mindstone

import android.os.Build
import android.os.Bundle
import androidx.appcompat.app.AppCompatActivity
import androidx.core.view.WindowCompat
import com.google.android.material.color.DynamicColors
import com.google.android.material.color.MaterialColors
import com.google.android.material.R as MaterialR

/**
 * A screen of the IDE: Material 3, with the wallpaper's colors on Android
 * 12+. The running game is not one of these.
 */
open class IdeActivity : AppCompatActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        DynamicColors.applyToActivityIfAvailable(this)
        super.onCreate(savedInstanceState)
        colorSystemBars()
    }

    /** The clock and the system's buttons must be readable in light and dark. */
    @Suppress("DEPRECATION")  // since Android 15 the bars have no color of their own
    private fun colorSystemBars() {
        val surface = themeColor(MaterialR.attr.colorSurface)
        val light = MaterialColors.isColorLight(surface)
        val bars = WindowCompat.getInsetsController(window, window.decorView)
        bars.isAppearanceLightStatusBars = light
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.VANILLA_ICE_CREAM) {
            window.statusBarColor = themeColor(MaterialR.attr.colorSurfaceContainer)
        }
        // Android 7 has no dark buttons for a light bar: it keeps the black one.
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            bars.isAppearanceLightNavigationBars = light
            if (Build.VERSION.SDK_INT < Build.VERSION_CODES.VANILLA_ICE_CREAM) window.navigationBarColor = surface
        }
    }
}
