package io.github.alerrandrov.mindstone

import android.app.Activity
import android.app.AlertDialog
import android.content.ActivityNotFoundException
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.content.pm.ActivityInfo
import android.graphics.Rect
import android.hardware.input.InputManager
import android.media.AudioManager
import android.net.Uri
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
import android.widget.Toast
import android.window.OnBackInvokedDispatcher
import java.io.File
import java.io.IOException

/**
 * Runs a script full screen. A game thread steps the interpreter at
 * config.fps; the screen follows config.orientation. Input comes from a
 * physical keyboard, gamepads (see [GameInput]) and touches on the screen,
 * which the script reads itself: the app draws no controls of its own.
 * Back, Esc or the gamepad's PS/Home button leave the game. Which script it
 * is, the app says: the IDE and the games made with it have a GameActivity each.
 */
abstract class GameScreen : Activity(), InputManager.InputDeviceListener {
    private var handle = 0L
    private lateinit var gameView: GameView
    private var keyboard: GameKeyboard? = null
    private val input = GameInput { handle }
    private var inputManager: InputManager? = null
    private var loop: Thread? = null
    protected var sound: GameSound? = null
        private set
    private var network: GameNetwork? = null
    @Volatile private var running = false
    private var vertical: Boolean? = null

    /**
     * Loads the script to run and returns its handle, or 0 to close the
     * screen. [storage] is where games outside a project save.
     */
    protected abstract fun open(storage: String): Long

    /** The game is over; [handle] still works, for its errors. */
    protected open fun ended(handle: Long) = Unit

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        // Above the keyboard's own: one left from the editor would take the first Back.
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            onBackInvokedDispatcher.registerOnBackInvokedCallback(OnBackInvokedDispatcher.PRIORITY_OVERLAY) {
                val shown = window.decorView.rootWindowInsets?.isVisible(WindowInsets.Type.ime()) == true
                if (keyboard?.open == true && shown) keyboard?.leaveField() else finish()
            }
        }
        handle = open(File(filesDir, "storage").path)
        if (handle == 0L) {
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

        network = GameNetwork(handle)
        sound = GameSound(handle, getSystemService(Context.AUDIO_SERVICE) as AudioManager)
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
                if (action == NativeEngine.TOUCH_UP) keyboard?.show()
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
        keyboard = GameKeyboard(gameView) { handle }
        gameView.keyboard = keyboard
        val root = FrameLayout(this).apply { setBackgroundColor(color(R.color.game_background)) }
        root.addView(gameView, FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
        setContentView(root)
        // The game shrinks to fit above the keyboard.
        window.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            drawBehindSystemBars()
            root.setOnApplyWindowInsetsListener { v, insets ->
                val i = insets.getInsets(WindowInsets.Type.displayCutout())
                val typing = insets.getInsets(WindowInsets.Type.ime()).bottom
                v.setPadding(i.left, i.top, i.right, maxOf(i.bottom, typing))
                WindowInsets.CONSUMED
            }
        } else {
            // Android does not shrink full screen windows by itself here.
            root.viewTreeObserver.addOnGlobalLayoutListener {
                val seen = Rect().also { root.getWindowVisibleDisplayFrame(it) }
                val covered = if (keyboard?.open == true) (root.height - seen.bottom).coerceAtLeast(0) else 0
                if (root.paddingBottom != covered) root.setPadding(0, 0, 0, covered)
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
        network?.close()
        if (stopped && silent && handle != 0L) {
            ended(handle)
            NativeEngine.destroy(handle)
        }
        handle = 0L
    }

    /**
     * Since Android 12, Back only hides an app opened by its icon; a game
     * stuck in an error would still be there when opened again. Android 16
     * calls the callback of [onCreate] instead of this.
     */
    @Deprecated("Deprecated in Java")
    @Suppress("DEPRECATION", "MissingSuperCall", "GestureBackNavigation")
    override fun onBackPressed() = finish()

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
            input.step()
            sound?.update()
            network?.update()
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
            val typing = NativeEngine.typing(handle)
            val copied = NativeEngine.copied(handle)
            val exported = NativeEngine.exported(handle, exportFile.path)
            runOnUiThread {
                if (!running) return@runOnUiThread
                gameView.show(frame, error)
                applyOrientation(wantsVertical)
                keyboard?.follow(typing)
                if (copied != null) {
                    (getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager)
                        .setPrimaryClip(ClipData.newPlainText("", copied))
                }
                if (exported != null) askWhereToSave(exported)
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

    // ------------------------------------------------------------ export

    /** What a script exports waits here: Android may close the game while the user looks for a folder. */
    private val exportFile get() = File(cacheDir, "exportar")

    @Suppress("DEPRECATION")  // the player has no androidx
    private fun askWhereToSave(name: String) {
        if (name.isEmpty()) return exportEnded(false)
        val ask = Intent(Intent.ACTION_CREATE_DOCUMENT)
            .addCategory(Intent.CATEGORY_OPENABLE)
            // A type that matches the name, or Android adds its own ending to it.
            .setType(if (name.endsWith(".wav", ignoreCase = true)) "audio/x-wav" else "application/octet-stream")
            .putExtra(Intent.EXTRA_TITLE, name)
        try {
            startActivityForResult(ask, EXPORT)
        } catch (e: ActivityNotFoundException) {
            exportEnded(false)
        }
    }

    @Deprecated("Deprecated in Java")
    @Suppress("DEPRECATION")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (requestCode != EXPORT) return
        val place = data?.data
        if (resultCode != RESULT_OK || place == null) {
            exportFile.delete()
            return
        }
        // It may be going to the cloud.
        Thread {
            val saved = export(place)
            runOnUiThread { exportEnded(saved) }
        }.start()
    }

    private fun export(place: Uri): Boolean = try {
        contentResolver.openOutputStream(place, "wt")!!.use { out -> exportFile.inputStream().use { it.copyTo(out) } }
        exportFile.delete()
        true
    } catch (e: IOException) {
        false
    } catch (e: RuntimeException) {  // whatever the other app throws
        false
    }

    private fun exportEnded(saved: Boolean) =
        Toast.makeText(this, if (saved) R.string.export_saved else R.string.export_failed, Toast.LENGTH_LONG).show()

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

    private companion object {
        const val TAG = "mindstone"
        const val EXPORT = 1
    }
}
