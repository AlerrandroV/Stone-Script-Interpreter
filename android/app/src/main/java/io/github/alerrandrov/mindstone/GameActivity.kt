package io.github.alerrandrov.mindstone

import android.app.Activity
import android.app.AlertDialog
import android.content.pm.ActivityInfo
import android.content.res.Configuration
import android.os.Build
import android.os.Bundle
import android.view.Gravity
import android.view.KeyEvent
import android.view.View
import android.view.ViewGroup
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.WindowManager
import android.widget.LinearLayout
import android.widget.Space

/**
 * Runs a script full screen: a game thread steps the interpreter at
 * config.fps, and the screen follows config.orientation.
 */
class GameActivity : Activity() {
    private var handle = 0L
    private lateinit var root: LinearLayout
    private lateinit var gameView: GameView
    private var loop: Thread? = null
    @Volatile private var running = false
    private var vertical: Boolean? = null

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val name = intent.getStringExtra(EXTRA_NAME) ?: run {
            finish()
            return
        }
        val store = ScriptStore(this)
        handle = NativeEngine.create(store.file(name).path, store.dir.path, store.storageDir.path)
        val loadErrors = parseDiagnostics(NativeEngine.loadErrors(handle))
        if (loadErrors.isNotEmpty()) {
            val message = loadErrors.joinToString("\n") { getString(R.string.status_error, it.line, it.message) }
            AlertDialog.Builder(this)
                .setTitle(R.string.cannot_run)
                .setMessage(message)
                .setPositiveButton(android.R.string.ok) { _, _ -> finish() }
                .setOnCancelListener { finish() }
                .show()
            return
        }

        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            window.attributes = window.attributes.apply {
                layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES
            }
        }
        gameView = GameView(this)
        root = LinearLayout(this).apply { setBackgroundColor(color(R.color.game_background)) }
        buildLayout()
        setContentView(root)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            drawBehindSystemBars()
            root.setOnApplyWindowInsetsListener { v, insets ->
                val i = insets.getInsets(WindowInsets.Type.displayCutout())
                v.setPadding(i.left, i.top, i.right, i.bottom)
                WindowInsets.CONSUMED
            }
        }
    }

    override fun onResume() {
        super.onResume()
        if (handle == 0L || !::gameView.isInitialized) return
        hideSystemBars()
        startLoop()
    }

    override fun onPause() {
        super.onPause()
        stopLoop()
    }

    override fun onDestroy() {
        super.onDestroy()
        // A script stuck in an endless loop never returns from step(); freeing
        // the engine under it would crash, so it is left to the process then.
        if (stopLoop() && handle != 0L) NativeEngine.destroy(handle)
        handle = 0L
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus && ::gameView.isInitialized) hideSystemBars()
    }

    override fun onConfigurationChanged(newConfig: Configuration) {
        super.onConfigurationChanged(newConfig)
        if (::gameView.isInitialized) buildLayout()
    }

    private fun startLoop() {
        if (running) return
        running = true
        loop = Thread({ runLoop() }, "mindstone-game").apply { start() }
    }

    /** Returns false if the game thread did not stop in time. */
    private fun stopLoop(): Boolean {
        running = false
        val thread = loop ?: return true
        thread.join(500)
        if (thread.isAlive) return false
        loop = null
        return true
    }

    private fun runLoop() {
        var next = System.nanoTime()
        while (running) {
            NativeEngine.step(handle)
            val frame = NativeEngine.frame(handle)
            val error = NativeEngine.lastError(handle)
            val wantsVertical = NativeEngine.configInt(handle, NativeEngine.CFG_VERTICAL) == 1
            val quit = NativeEngine.quitRequested(handle)
            runOnUiThread {
                if (!running) return@runOnUiThread
                gameView.show(frame, error)
                applyOrientation(wantsVertical)
                if (quit) finish()
            }
            if (quit) break
            val fps = NativeEngine.configInt(handle, NativeEngine.CFG_FPS).coerceIn(1, 240)
            next += 1_000_000_000L / fps
            val wait = next - System.nanoTime()
            if (wait > 0) {
                Thread.sleep(wait / 1_000_000, (wait % 1_000_000).toInt())
            } else {
                next = System.nanoTime()  // running late: do not try to catch up
            }
        }
    }

    /** SPEC 15.1: config.orientation picks the screen orientation. */
    private fun applyOrientation(wantsVertical: Boolean) {
        if (vertical == wantsVertical) return
        vertical = wantsVertical
        requestedOrientation = if (wantsVertical) {
            ActivityInfo.SCREEN_ORIENTATION_SENSOR_PORTRAIT
        } else {
            ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE
        }
    }

    private fun press(action: Int) {
        if (handle != 0L) NativeEngine.press(handle, action)
    }

    private fun release(action: Int) {
        if (handle != 0L) NativeEngine.release(handle, action)
    }

    /** Portrait: screen above the controls. Landscape: controls on both sides. */
    private fun buildLayout() {
        (gameView.parent as? ViewGroup)?.removeView(gameView)
        root.removeAllViews()
        val landscape = resources.configuration.orientation == Configuration.ORIENTATION_LANDSCAPE
        val pad = dp(12)
        if (landscape) {
            root.orientation = LinearLayout.HORIZONTAL
            root.gravity = Gravity.CENTER_VERTICAL
            root.addView(dpad(), LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply {
                setMargins(pad, pad, pad, pad)
            })
            root.addView(gameView, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 1f))
            root.addView(buttons(), LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply {
                setMargins(pad, pad, pad, pad)
            })
        } else {
            root.orientation = LinearLayout.VERTICAL
            root.gravity = Gravity.NO_GRAVITY
            root.addView(gameView, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))
            val controls = LinearLayout(this).apply {
                orientation = LinearLayout.HORIZONTAL
                gravity = Gravity.CENTER_VERTICAL
                setPadding(pad, pad, pad, pad * 2)
                addView(dpad())
                addView(Space(context), LinearLayout.LayoutParams(0, 1, 1f))
                addView(buttons())
            }
            root.addView(controls, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))
        }
    }

    private fun button(label: String, action: Int): View =
        PadButton(this, label, action, ::press, ::release)

    private fun grid(cells: List<List<Pair<String, Int>?>>): LinearLayout {
        val size = dp(58)
        return LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            for (rowCells in cells) {
                val row = LinearLayout(context).apply { orientation = LinearLayout.HORIZONTAL }
                for (cell in rowCells) {
                    val view = if (cell == null) Space(context) else button(cell.first, cell.second)
                    row.addView(view, LinearLayout.LayoutParams(size, size))
                }
                addView(row)
            }
        }
    }

    private fun dpad() = grid(
        listOf(
            listOf(null, "▲" to NativeEngine.UP, null),
            listOf("◀" to NativeEngine.LEFT, null, "▶" to NativeEngine.RIGHT),
            listOf(null, "▼" to NativeEngine.DOWN, null),
        )
    )

    private fun buttons() = grid(
        listOf(
            listOf("L" to NativeEngine.BUMP_L, "R" to NativeEngine.BUMP_R),
            listOf("1" to NativeEngine.ABILITY1, "2" to NativeEngine.ABILITY2),
            listOf("B" to NativeEngine.BACK, "A" to NativeEngine.PRIMARY),
        )
    )

    // Physical keyboards and gamepads.
    private fun actionFor(keyCode: Int): Int = when (keyCode) {
        KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_A -> NativeEngine.LEFT
        KeyEvent.KEYCODE_DPAD_RIGHT, KeyEvent.KEYCODE_D -> NativeEngine.RIGHT
        KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_W -> NativeEngine.UP
        KeyEvent.KEYCODE_DPAD_DOWN, KeyEvent.KEYCODE_S -> NativeEngine.DOWN
        KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_SPACE, KeyEvent.KEYCODE_DPAD_CENTER,
        KeyEvent.KEYCODE_BUTTON_A -> NativeEngine.PRIMARY
        KeyEvent.KEYCODE_X, KeyEvent.KEYCODE_BUTTON_B -> NativeEngine.BACK
        KeyEvent.KEYCODE_Q, KeyEvent.KEYCODE_BUTTON_X -> NativeEngine.ABILITY1
        KeyEvent.KEYCODE_E, KeyEvent.KEYCODE_BUTTON_Y -> NativeEngine.ABILITY2
        KeyEvent.KEYCODE_Z, KeyEvent.KEYCODE_BUTTON_L1 -> NativeEngine.BUMP_L
        KeyEvent.KEYCODE_C, KeyEvent.KEYCODE_BUTTON_R1 -> NativeEngine.BUMP_R
        else -> -1
    }

    override fun onKeyDown(keyCode: Int, event: KeyEvent): Boolean {
        val action = actionFor(keyCode)
        if (action < 0) return super.onKeyDown(keyCode, event)
        if (event.repeatCount == 0) press(action)
        return true
    }

    override fun onKeyUp(keyCode: Int, event: KeyEvent): Boolean {
        val action = actionFor(keyCode)
        if (action < 0) return super.onKeyUp(keyCode, event)
        release(action)
        return true
    }

    @Suppress("DEPRECATION")
    private fun hideSystemBars() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            window.insetsController?.let {
                it.hide(WindowInsets.Type.systemBars())
                it.systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            }
        } else {
            window.decorView.systemUiVisibility = View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY or
                View.SYSTEM_UI_FLAG_FULLSCREEN or View.SYSTEM_UI_FLAG_HIDE_NAVIGATION or
                View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN or View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION or
                View.SYSTEM_UI_FLAG_LAYOUT_STABLE
        }
    }

    companion object {
        const val EXTRA_NAME = "name"
    }
}
