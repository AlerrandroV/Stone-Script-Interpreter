package io.github.alerrandrov.mindstone

import android.app.Activity
import android.app.AlertDialog
import android.content.Context
import android.content.Intent
import android.content.pm.ActivityInfo
import android.hardware.input.InputManager
import android.media.AudioManager
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.util.Log
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.WindowManager
import android.widget.FrameLayout

/**
 * Runs a script full screen. A game thread steps the interpreter at
 * config.fps; the screen follows config.orientation. Input comes from a
 * physical keyboard, gamepads (see [GameInput]) and touches on the screen,
 * which the script reads itself: the app draws no controls of its own.
 * Back, Esc or the gamepad's PS/Home button leave the game.
 */
class GameActivity : Activity(), InputManager.InputDeviceListener {
    private var handle = 0L
    private lateinit var gameView: GameView
    private val input = GameInput { handle }
    private var inputManager: InputManager? = null
    private var loop: Thread? = null
    private var sound: GameSound? = null
    @Volatile private var running = false
    private var vertical: Boolean? = null
    private var runName: String? = null  // reported to the console when the game ends

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val storage = java.io.File(filesDir, "storage").path  // of games outside a project
        val path = intent.getStringExtra(EXTRA_PATH)
        if (intent.getBooleanExtra(EXTRA_BUNDLED, false)) {
            val game = assets.open(BUNDLED_GAME).use { it.readBytes() }
            handle = NativeEngine.createBundle(game, storage)
        } else if (path != null) {
            val file = java.io.File(path)
            runName = file.name
            val projects = ProjectStore.open(this)
            val project = projects.projectOf(file)
            // In a project, imports and saves are the project's; elsewhere, imports come from the file's folder.
            handle = if (project != null) {
                val dir = project.dir.path
                // The same spelling of the path as the folder's, which names the saves.
                val script = project.file(project.relative(file)!!).path
                NativeEngine.create(script, dir, project.saves.path, dir, projects.globalPackages.path)
            } else {
                NativeEngine.create(file.path, file.absoluteFile.parent ?: "/", storage, null,
                    projects.globalPackages.path)
            }
        } else {
            finish()
            return
        }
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

        sound = GameSound(handle)
        volumeControlStream = AudioManager.STREAM_MUSIC
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            window.attributes = window.attributes.apply {
                layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES
            }
        }
        gameView = GameView(this)
        gameView.pointer = object : GameView.Pointer {
            override fun touch(action: Int, slot: Int, x: Int, y: Int) {
                if (handle != 0L) NativeEngine.touch(handle, action, slot, x, y)
            }
            override fun mouseMove(x: Int, y: Int) {
                if (handle != 0L) NativeEngine.mouseMove(handle, x, y)
            }
            override fun mouseButton(button: String, down: Boolean) {
                if (handle != 0L) NativeEngine.mouseButton(handle, button, down)
            }
            override fun mouseWheel(delta: Int) {
                if (handle != 0L) NativeEngine.mouseWheel(handle, delta)
            }
        }
        val root = FrameLayout(this).apply { setBackgroundColor(color(R.color.game_background)) }
        root.addView(gameView, FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
        setContentView(root)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            drawBehindSystemBars()
            root.setOnApplyWindowInsetsListener { v, insets ->
                val i = insets.getInsets(WindowInsets.Type.displayCutout())
                v.setPadding(i.left, i.top, i.right, i.bottom)
                WindowInsets.CONSUMED
            }
        }
        inputManager = getSystemService(Context.INPUT_SERVICE) as InputManager
    }

    override fun onResume() {
        super.onResume()
        if (handle == 0L || !::gameView.isInitialized) return
        hideSystemBars()
        // Gamepads already connected get their slots first, in device order.
        for (id in InputDevice.getDeviceIds()) input.deviceAdded(InputDevice.getDevice(id))
        inputManager?.registerInputDeviceListener(this, Handler(Looper.getMainLooper()))
        sound?.resume()
        startLoop()
    }

    override fun onPause() {
        super.onPause()
        inputManager?.unregisterInputDeviceListener(this)
        releaseInput()
        stopLoop()
        sound?.pause()
    }

    override fun onDestroy() {
        super.onDestroy()
        // A script stuck in an endless loop never returns from step(); freeing
        // the engine under it would crash, so it is left to the process then.
        val stopped = stopLoop()
        val silent = sound?.close() ?: true
        if (stopped && silent && handle != 0L) {
            runName?.let { name ->
                val load = parseDiagnostics(NativeEngine.loadErrors(handle)).joinToString("\n") { "linha ${it.line}: ${it.message}" }
                ConsoleSession.gameEnded(name, load, NativeEngine.errors(handle))
            }
            NativeEngine.destroy(handle)
        }
        handle = 0L
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (!::gameView.isInitialized) return
        if (hasFocus) hideSystemBars() else releaseInput()
    }

    // ------------------------------------------------------------ input

    private fun releaseInput() {
        input.releaseAll()
        if (::gameView.isInitialized) gameView.releaseMouse()
        if (handle != 0L) NativeEngine.touch(handle, NativeEngine.TOUCH_CANCEL, 0, 0, 0)
    }

    override fun onInputDeviceAdded(deviceId: Int) = input.deviceAdded(InputDevice.getDevice(deviceId))
    override fun onInputDeviceRemoved(deviceId: Int) = input.deviceRemoved(deviceId)
    override fun onInputDeviceChanged(deviceId: Int) {}

    private fun leavesGame(event: KeyEvent) =
        event.keyCode == KeyEvent.KEYCODE_ESCAPE || event.keyCode == KeyEvent.KEYCODE_BUTTON_MODE

    // System keys (Back, volume...) keep their normal behaviour.
    override fun onKeyDown(keyCode: Int, event: KeyEvent): Boolean {
        if (event.isSystem) return super.onKeyDown(keyCode, event)
        if (leavesGame(event)) {
            finish()
            return true
        }
        return input.onKey(event, down = true) || super.onKeyDown(keyCode, event)
    }

    override fun onKeyUp(keyCode: Int, event: KeyEvent): Boolean {
        if (event.isSystem || leavesGame(event)) return super.onKeyUp(keyCode, event)
        return input.onKey(event, down = false) || super.onKeyUp(keyCode, event)
    }

    override fun onGenericMotionEvent(event: MotionEvent): Boolean =
        input.onMotion(event) || super.onGenericMotionEvent(event)

    // ------------------------------------------------------------ game loop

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
        var stepNanos = 0L
        var frames = 0
        var since = System.nanoTime()
        while (running) {
            val started = System.nanoTime()
            NativeEngine.step(handle)
            sound?.update()
            stepNanos += System.nanoTime() - started
            // Every 5 s, log the real frame rate and the interpreter's share.
            if (++frames == 150) {
                val now = System.nanoTime()
                Log.i(TAG, "%.1f fps, script %.2f ms/frame".format(150e9 / (now - since), stepNanos / 150e6))
                frames = 0
                stepNanos = 0
                since = now
            }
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
        const val EXTRA_BUNDLED = "bundled"
        const val EXTRA_PATH = "path"

        /** Runs any script file (from the terminal or the console). */
        fun runFile(context: Context, file: java.io.File) {
            context.startActivity(Intent(context, GameActivity::class.java).putExtra(EXTRA_PATH, file.absolutePath))
        }
        private const val BUNDLED_GAME = "game.msb"

        /** True in an app made with `mindstone build`, which carries its game in the assets. */
        fun hasBundledGame(context: Context): Boolean =
            context.assets.list("").orEmpty().contains(BUNDLED_GAME)
        private const val TAG = "mindstone"
    }
}
