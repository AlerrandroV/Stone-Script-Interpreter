package io.github.alerrandrov.mindstone

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Typeface
import android.text.Layout
import android.text.StaticLayout
import android.text.TextPaint
import android.text.TextUtils
import android.util.SparseArray
import android.view.InputDevice
import android.view.MotionEvent
import android.view.View
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputConnection
import kotlin.math.max
import kotlin.math.min
import kotlin.math.roundToInt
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
        color = context.color(R.color.game_error)
        textSize = context.dp(15).toFloat()
        typeface = Typeface.DEFAULT_BOLD
    }
    private var errorLayout: StaticLayout? = null
    private var errorLayoutText = ""
    private var errorLayoutWidth = 0
    private val glyphs = SparseArray<String>()

    // The characters of pictures, a pixel for each of their 2x4 dots.
    private var blocks: Bitmap? = null
    private var blockPixels = IntArray(0)
    private val blockPaint = Paint().apply { isFilterBitmap = false }

    /** Where touches and the mouse go, in grid cells (SPEC 15.7 and 15.8). */
    interface Pointer {
        fun touch(action: Int, slot: Int, x: Int, y: Int)  // action: NativeEngine.TOUCH_*
        fun mouseMove(x: Int, y: Int)
        fun mouseButton(button: String, down: Boolean)
        fun mouseWheel(delta: Int)
    }

    var pointer: Pointer? = null
    var keyboard: GameKeyboard? = null

    override fun onCheckIsTextEditor() = keyboard?.open == true

    override fun onCreateInputConnection(outAttrs: EditorInfo): InputConnection? =
        keyboard?.takeIf { it.open }?.connect(outAttrs)

    // Mouse buttons held, as MotionEvent.BUTTON_* bits.
    private var mouseButtons = 0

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
            pointer?.touch(action, slot, column(event.getX(index)), row(event.getY(index)))
        }
    }

    private fun isMouse(event: MotionEvent) =
        event.isFromSource(InputDevice.SOURCE_MOUSE) || event.getToolType(0) == MotionEvent.TOOL_TYPE_MOUSE

    /**
     * Compares the event's buttons with the ones held and reports the
     * changes. As in the terminal, the left button is also finger 0.
     */
    private fun syncMouseButtons(state: Int, x: Int, y: Int) {
        val p = pointer ?: return
        val changed = state xor mouseButtons
        for ((bit, name) in MOUSE_BUTTONS) {
            if (changed and bit == 0) continue
            val down = state and bit != 0
            p.mouseButton(name, down)
            if (bit == MotionEvent.BUTTON_PRIMARY) {
                p.touch(if (down) NativeEngine.TOUCH_DOWN else NativeEngine.TOUCH_UP, 0, x, y)
            }
        }
        mouseButtons = state
    }

    private fun onMouse(event: MotionEvent): Boolean {
        val p = pointer ?: return false
        val x = column(event.x)
        val y = row(event.y)
        p.mouseMove(x, y)
        when (event.actionMasked) {
            MotionEvent.ACTION_SCROLL -> {
                val v = event.getAxisValue(MotionEvent.AXIS_VSCROLL)
                if (v != 0f) p.mouseWheel(if (v > 0) max(1, v.roundToInt()) else min(-1, v.roundToInt()))
            }
            // Lifting the last button ends the gesture, whatever buttonState says.
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> syncMouseButtons(0, x, y)
            else -> {
                if (mouseButtons and MotionEvent.BUTTON_PRIMARY != 0) p.touch(NativeEngine.TOUCH_MOVE, 0, x, y)
                syncMouseButtons(event.buttonState and MOUSE_BUTTON_BITS, x, y)
            }
        }
        if (event.actionMasked == MotionEvent.ACTION_UP) performClick()
        return true
    }

    /** Releases the mouse buttons, for when the game loses focus. */
    fun releaseMouse() {
        if (mouseButtons != 0) syncMouseButtons(0, -1, -1)
    }

    // Hover, wheel and button changes: a mouse with no button held.
    override fun onGenericMotionEvent(event: MotionEvent): Boolean {
        if (cols > 0 && cellW > 0f && isMouse(event) && onMouse(event)) return true
        return super.onGenericMotionEvent(event)
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        if (cols == 0 || cellW <= 0f || pointer == null) return super.onTouchEvent(event)
        if (isMouse(event)) return onMouse(event)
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
            MotionEvent.ACTION_CANCEL -> pointer?.touch(NativeEngine.TOUCH_CANCEL, 0, 0, 0)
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
        var pictures = false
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
            for (cx in 0 until cols) if (isBlock(f[row + cx * 3])) pictures = true
        }
        if (pictures) drawBlocks(canvas, f)
        for (y in 0 until rows) {
            val row = 4 + y * cols * 3
            val top = originY + y * cellH
            for (cx in 0 until cols) {
                val cp = f[row + cx * 3]
                if (cp != ' '.code && cp > 0 && !isBlock(cp)) {
                    textPaint.color = f[row + cx * 3 + 1]
                    canvas.drawText(glyph(cp), originX + cx * cellW, top + baseline, textPaint)
                }
            }
        }
        if (error.isNotEmpty()) drawError(canvas)
    }

    private fun isBlock(cp: Int) = cp and 0xFF.inv() == BLOCKS

    /** The characters of pictures (stone::block_dot), with square dots that fill them. */
    private fun drawBlocks(canvas: Canvas, f: IntArray) {
        val w = cols * 2
        val h = rows * 4
        val bitmap = blocks?.takeIf { it.width == w && it.height == h }
            ?: Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888).also {
                blocks = it
                blockPixels = IntArray(w * h)
            }
        blockPixels.fill(0)
        for (y in 0 until h) {
            for (x in 0 until w) {
                val cell = 4 + (y / 4 * cols + x / 2) * 3
                if (!isBlock(f[cell])) continue
                val bit = if (y % 4 == 3) 6 + x % 2 else 3 * (x % 2) + y % 4
                blockPixels[y * w + x] = f[cell + if (f[cell] shr bit and 1 != 0) 1 else 2]
            }
        }
        bitmap.setPixels(blockPixels, 0, w, 0, 0, w, h)
        canvas.drawBitmap(bitmap, null, RectF(originX, originY, originX + cellW * cols, originY + cellH * rows), blockPaint)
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

    private companion object {
        const val BLOCKS = 0x10F800  // stone::kBlocks
        val MOUSE_BUTTONS = listOf(
            MotionEvent.BUTTON_PRIMARY to "left",
            MotionEvent.BUTTON_SECONDARY to "right",
            MotionEvent.BUTTON_TERTIARY to "middle",
        )
        const val MOUSE_BUTTON_BITS = MotionEvent.BUTTON_PRIMARY or MotionEvent.BUTTON_SECONDARY or MotionEvent.BUTTON_TERTIARY
    }
}
