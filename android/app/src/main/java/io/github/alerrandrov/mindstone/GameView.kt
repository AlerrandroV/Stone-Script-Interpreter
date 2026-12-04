package io.github.alerrandrov.mindstone

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Typeface
import android.text.Layout
import android.text.StaticLayout
import android.text.TextPaint
import android.text.TextUtils
import android.util.SparseArray
import android.view.MotionEvent
import android.view.View
import kotlin.math.min
import kotlin.math.round

/**
 * Draws the script's ASCII grid, scaled to fit while keeping the cell shape.
 * Frames come from NativeEngine.frame():
 * [width, height, background, 0, then code point, fg, bg per cell].
 */
class GameView(context: Context) : View(context) {
    private var frame: IntArray? = null
    private var error = ""
    private var cols = 0
    private var rows = 0
    private var cellW = 0f
    private var cellH = 0f
    private var originX = 0f
    private var originY = 0f
    private var baseline = 0f

    private val textPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { typeface = Typeface.MONOSPACE }
    private val fillPaint = Paint()
    private val errorPaint = TextPaint(Paint.ANTI_ALIAS_FLAG).apply {
        color = context.color(R.color.error)
        textSize = context.dp(15).toFloat()
        typeface = Typeface.DEFAULT_BOLD
    }
    private var errorLayout: StaticLayout? = null
    private var errorLayoutText = ""
    private var errorLayoutWidth = 0
    private val glyphs = SparseArray<String>()

    /** Receives touches as (action, finger, column, row); see NativeEngine.TOUCH_*. */
    var onTouch: ((action: Int, slot: Int, x: Int, y: Int) -> Unit)? = null

    // Glyph proportions of the monospace font, per unit of text size.
    private val glyphWidth: Float
    private val glyphHeight: Float
    private val glyphAscent: Float

    init {
        textPaint.textSize = 100f
        glyphWidth = textPaint.measureText("M") / 100f
        val fm = textPaint.fontMetrics
        glyphHeight = (fm.descent - fm.ascent) / 100f
        glyphAscent = -fm.ascent / 100f
    }

    fun show(newFrame: IntArray, newError: String) {
        frame = newFrame
        error = newError
        if (newFrame[0] != cols || newFrame[1] != rows) {
            cols = newFrame[0]
            rows = newFrame[1]
            layoutGrid()
        }
        invalidate()
    }

    override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
        layoutGrid()
    }

    private fun layoutGrid() {
        if (cols <= 0 || rows <= 0 || width == 0 || height == 0) return
        val size = min(width / (cols * glyphWidth), height / (rows * glyphHeight))
        textPaint.textSize = size
        cellW = glyphWidth * size
        cellH = glyphHeight * size
        originX = (width - cellW * cols) / 2f
        originY = (height - cellH * rows) / 2f
        baseline = glyphAscent * size
    }

    // Touches outside the grid count as its nearest edge, so a finger that
    // slides off a virtual stick keeps pushing it.
    private fun column(px: Float) = ((px - originX) / cellW).toInt().coerceIn(0, cols - 1)
    private fun row(py: Float) = ((py - originY) / cellH).toInt().coerceIn(0, rows - 1)

    private fun sendTouch(event: MotionEvent, index: Int, action: Int) {
        val slot = event.getPointerId(index)
        if (slot < NativeEngine.TOUCH_SLOTS) {
            onTouch?.invoke(action, slot, column(event.getX(index)), row(event.getY(index)))
        }
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        if (cols == 0 || cellW <= 0f || onTouch == null) return super.onTouchEvent(event)
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN ->
                sendTouch(event, event.actionIndex, NativeEngine.TOUCH_DOWN)
            MotionEvent.ACTION_MOVE ->
                for (i in 0 until event.pointerCount) sendTouch(event, i, NativeEngine.TOUCH_MOVE)
            MotionEvent.ACTION_POINTER_UP -> sendTouch(event, event.actionIndex, NativeEngine.TOUCH_UP)
            MotionEvent.ACTION_UP -> {
                sendTouch(event, event.actionIndex, NativeEngine.TOUCH_UP)
                performClick()
            }
            MotionEvent.ACTION_CANCEL -> onTouch?.invoke(NativeEngine.TOUCH_CANCEL, 0, 0, 0)
        }
        return true
    }

    // The game reads touches itself; a click only matters for accessibility.
    override fun performClick(): Boolean = super.performClick()

    private fun glyph(cp: Int): String {
        var s = glyphs.get(cp)
        if (s == null) {
            s = String(Character.toChars(cp))
            glyphs.put(cp, s)
        }
        return s
    }

    override fun onDraw(canvas: Canvas) {
        val f = frame
        canvas.drawColor(Color.BLACK)
        if (f == null || cols == 0) return
        if (f[2] != 0) {
            fillPaint.color = f[2]
            canvas.drawRect(originX, originY, originX + cellW * cols, originY + cellH * rows, fillPaint)
        }
        for (y in 0 until rows) {
            val row = 4 + y * cols * 3
            val top = originY + y * cellH
            // Backgrounds: neighbouring cells of the same color become one
            // rectangle, on whole pixels so no seams show between cells.
            val rectTop = round(top)
            val rectBottom = round(top + cellH)
            var x = 0
            while (x < cols) {
                val bg = f[row + x * 3 + 2]
                var end = x + 1
                while (end < cols && f[row + end * 3 + 2] == bg) end++
                if (bg != 0) {
                    fillPaint.color = bg
                    canvas.drawRect(round(originX + x * cellW), rectTop, round(originX + end * cellW), rectBottom, fillPaint)
                }
                x = end
            }
            for (cx in 0 until cols) {
                val cp = f[row + cx * 3]
                if (cp != ' '.code && cp > 0) {
                    textPaint.color = f[row + cx * 3 + 1]
                    canvas.drawText(glyph(cp), originX + cx * cellW, top + baseline, textPaint)
                }
            }
        }
        if (error.isNotEmpty()) drawError(canvas)
    }

    /** The script error, at the bottom, wrapped to at most three lines. */
    private fun drawError(canvas: Canvas) {
        val pad = context.dp(10)
        val textWidth = (width - pad * 2).coerceAtLeast(1)
        if (errorLayout == null || errorLayoutText != error || errorLayoutWidth != textWidth) {
            errorLayout = StaticLayout.Builder.obtain(error, 0, error.length, errorPaint, textWidth)
                .setAlignment(Layout.Alignment.ALIGN_NORMAL)
                .setMaxLines(3)
                .setEllipsize(TextUtils.TruncateAt.END)
                .build()
            errorLayoutText = error
            errorLayoutWidth = textWidth
        }
        val layout = errorLayout ?: return
        val boxHeight = layout.height + pad * 2
        fillPaint.color = 0xE6000000.toInt()
        canvas.drawRect(0f, (height - boxHeight).toFloat(), width.toFloat(), height.toFloat(), fillPaint)
        canvas.save()
        canvas.translate(pad.toFloat(), (height - boxHeight + pad).toFloat())
        layout.draw(canvas)
        canvas.restore()
    }
}
