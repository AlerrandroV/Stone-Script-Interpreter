package io.github.alerrandrov.mindstone

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.RectF
import android.view.HapticFeedbackConstants
import android.view.MotionEvent
import android.view.View

/**
 * An on-screen game button. It reports press and release separately, so a
 * script sees `leftBegin`, `left` while held, and `leftEnd`.
 */
@SuppressLint("ViewConstructor")
class PadButton(
    context: Context,
    private val label: String,
    private val action: Int,
    private val onPress: (Int) -> Unit,
    private val onRelease: (Int) -> Unit,
) : View(context) {
    private var down = false
    private val bounds = RectF()
    private val fill = Paint(Paint.ANTI_ALIAS_FLAG)
    private val text = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        textAlign = Paint.Align.CENTER
        color = context.color(R.color.text)
    }

    init {
        contentDescription = label
        isHapticFeedbackEnabled = true
    }

    override fun onDraw(canvas: Canvas) {
        val inset = width * 0.06f
        bounds.set(inset, inset, width - inset, height - inset)
        fill.color = context.color(if (down) R.color.pad_down else R.color.pad)
        val radius = bounds.width() * 0.28f
        canvas.drawRoundRect(bounds, radius, radius, fill)
        text.textSize = height * 0.36f
        val y = bounds.centerY() - (text.descent() + text.ascent()) / 2f
        canvas.drawText(label, bounds.centerX(), y, text)
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                down = true
                performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY)
                onPress(action)
                invalidate()
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> if (down) {
                down = false
                onRelease(action)
                invalidate()
            }
        }
        return true
    }
}
