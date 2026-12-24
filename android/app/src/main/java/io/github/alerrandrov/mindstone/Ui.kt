package io.github.alerrandrov.mindstone

import android.app.Activity
import android.content.Context
import android.graphics.Typeface
import android.os.Build
import android.util.TypedValue
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.view.WindowInsets
import android.widget.LinearLayout
import android.widget.TextView
import com.google.android.material.appbar.MaterialToolbar
import com.google.android.material.button.MaterialButton
import com.google.android.material.color.MaterialColors
import kotlin.math.roundToInt

fun Context.dp(value: Int): Int = (value * resources.displayMetrics.density).roundToInt()

fun Context.color(id: Int): Int = getColor(id)

/** A color of the theme, such as colorSurface: follows light, dark and the wallpaper. */
fun Context.themeColor(attr: Int): Int = MaterialColors.getColor(this, attr, "MindStone")

/** A drawable of the theme, such as selectableItemBackground. */
fun Context.themeResource(attr: Int): Int =
    TypedValue().also { theme.resolveAttribute(attr, it, true) }.resourceId

/**
 * Draws behind the system bars on Android 11+ and pads [root] so nothing
 * hides under them (Android 15+ always draws edge to edge). With [withIme],
 * the keyboard height is included so the editor shrinks instead of being
 * covered.
 */
fun Activity.fitSystemBars(root: View, withIme: Boolean) {
    if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R) return
    drawBehindSystemBars()
    root.setOnApplyWindowInsetsListener { v, insets ->
        var types = WindowInsets.Type.systemBars() or WindowInsets.Type.displayCutout()
        if (withIme) types = types or WindowInsets.Type.ime()
        val i = insets.getInsets(types)
        v.setPadding(i.left, i.top, i.right, i.bottom)
        WindowInsets.CONSUMED
    }
}

/** Android 11-14 need opting in; Android 15+ always draws behind the bars. */
@Suppress("DEPRECATION")
fun Activity.drawBehindSystemBars() {
    if (Build.VERSION.SDK_INT in Build.VERSION_CODES.R until Build.VERSION_CODES.VANILLA_ICE_CREAM) {
        window.setDecorFitsSystemWindows(false)
    }
}

/**
 * A column that says when it gets too short for all its bars: a phone on its
 * side with the keyboard open. Hiding some of them then keeps room for text.
 */
class CompactColumn(context: Context, private val onCompact: (Boolean) -> Unit) : LinearLayout(context) {
    private var compact = false

    init {
        orientation = VERTICAL
    }

    override fun onMeasure(widthMeasureSpec: Int, heightMeasureSpec: Int) {
        // The keyboard's height may be in the padding (see fitSystemBars).
        val room = MeasureSpec.getSize(heightMeasureSpec) - paddingTop - paddingBottom
        val now = room < context.dp(280)
        if (now != compact) {
            compact = now
            onCompact(now)  // before measuring the children, so it counts in this pass
        }
        super.onMeasure(widthMeasureSpec, heightMeasureSpec)
    }
}

fun Activity.makeToolbar(title: String): MaterialToolbar = MaterialToolbar(this).apply {
    this.title = title
    setBackgroundColor(themeColor(com.google.android.material.R.attr.colorSurfaceContainer))
}

/** For a screen that is left with the arrow. */
fun Activity.makeBackToolbar(title: String): MaterialToolbar = makeToolbar(title).apply {
    setNavigationIcon(R.drawable.ic_back)
    setNavigationContentDescription(R.string.back)
    setNavigationOnClickListener { finish() }
}

/** The whole width of a column. */
fun Context.wide(top: Int = 0) =
    LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { topMargin = dp(top) }

fun Context.textButton(label: Int, onClick: () -> Unit) =
    MaterialButton(this, null, androidx.appcompat.R.attr.borderlessButtonStyle).apply {
        setText(label)
        setOnClickListener { onClick() }
    }

/** A flat text button used in bars. */
fun Context.barButton(label: String, onClick: () -> Unit): TextView = TextView(this).apply {
    text = label
    typeface = Typeface.MONOSPACE
    setTextSize(TypedValue.COMPLEX_UNIT_SP, 18f)
    setTextColor(themeColor(com.google.android.material.R.attr.colorOnSurface))
    gravity = Gravity.CENTER
    minWidth = dp(48)
    minHeight = dp(48)
    setPadding(dp(10), dp(8), dp(10), dp(8))
    isClickable = true
    isFocusable = false
    setBackgroundResource(context.themeResource(android.R.attr.selectableItemBackground))
    setOnClickListener { onClick() }
}
