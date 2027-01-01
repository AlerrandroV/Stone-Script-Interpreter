package io.github.alerrandrov.mindstone

/** Where a program without a screen prints and reads what is typed. C++ calls it, inside [NativeEngine.step]. */
interface TextScreen {
    fun print(text: String)

    /** Shows the question and waits for a line; null if there are no more. */
    fun ask(question: String): String?
}

/** Bridge to the C++ interpreter (player/cpp/engine_jni.cpp): one running script. */
object NativeEngine {
    init {
        System.loadLibrary("mindstone_jni")
    }

    // configInt keys; keep in sync with engine_jni.cpp.
    const val CFG_FPS = 0
    const val CFG_WIDTH = 1
    const val CFG_HEIGHT = 2
    const val CFG_VERTICAL = 3
    const val CFG_BORDER = 4

    // The ten input actions, in the interpreter's order (SPEC 15.3).
    const val LEFT = 0
    const val RIGHT = 1
    const val UP = 2
    const val DOWN = 3
    const val PRIMARY = 4
    const val BACK = 5
    const val ABILITY1 = 6
    const val ABILITY2 = 7
    const val BUMP_L = 8
    const val BUMP_R = 9

    // Gamepad axes, in the order of stone::Gamepad::Axis.
    const val AXIS_LX = 0
    const val AXIS_LY = 1
    const val AXIS_RX = 2
    const val AXIS_RY = 3
    const val AXIS_L2 = 4
    const val AXIS_R2 = 5

    /**
     * Loads a script of the project in [projectDir]. With [storageBase], the
     * scripts under it name their saves by the path inside it, so the project
     * can be renamed; without it, by the full path. [args] is `sys.args`, and
     * [filesDir] the folder `file` works in, null for the project's own. With
     * [text] there is no screen: what it prints goes there.
     */
    @JvmStatic external fun create(path: String, projectDir: String, storageDir: String, storageBase: String?,
                                   globalPackages: String, args: Array<String> = emptyArray(),
                                   filesDir: String? = null, text: TextScreen? = null): Long
    /** A game made with `mindstone build`: the bytes of assets/game.msb. */
    @JvmStatic external fun createBundle(data: ByteArray, storageDir: String): Long
    @JvmStatic external fun destroy(handle: Long)
    @JvmStatic external fun loadErrors(handle: Long): String
    @JvmStatic external fun step(handle: Long)
    @JvmStatic external fun frame(handle: Long): IntArray
    @JvmStatic external fun press(handle: Long, action: Int)
    @JvmStatic external fun release(handle: Long, action: Int)
    @JvmStatic external fun keyEvent(handle: Long, name: String, down: Boolean)
    @JvmStatic external fun textEvent(handle: Long, text: String)
    @JvmStatic external fun padConnected(handle: Long, index: Int, connected: Boolean, name: String)
    @JvmStatic external fun padButton(handle: Long, index: Int, name: String, down: Boolean)
    @JvmStatic external fun padAxis(handle: Long, index: Int, axis: Int, value: Float)

    // Touch actions (keep in sync with Runtime::TouchAction).
    const val TOUCH_DOWN = 0
    const val TOUCH_MOVE = 1
    const val TOUCH_UP = 2
    const val TOUCH_CANCEL = 3
    const val TOUCH_SLOTS = 10
    @JvmStatic external fun touch(handle: Long, action: Int, slot: Int, x: Int, y: Int)
    @JvmStatic external fun mouseMove(handle: Long, x: Int, y: Int)
    @JvmStatic external fun mouseButton(handle: Long, button: String, down: Boolean)
    @JvmStatic external fun mouseWheel(handle: Long, delta: Int)

    // Sound; keep in sync with Runtime::AudioOutput. These never wait for a running step.
    const val AUDIO_NONE = 0
    const val AUDIO_WAITING = 1
    const val AUDIO_ON = 2
    @JvmStatic external fun setAudioOutput(handle: Long, output: Int)
    /** Something has played, so the output is worth opening. */
    @JvmStatic external fun audioUsed(handle: Long): Boolean
    /** Fills [out] with the next stereo samples, [rate] a second. */
    @JvmStatic external fun mix(handle: Long, out: ShortArray, rate: Int)

    // The scripts' http; see GameNetwork. These never wait for a running step.
    /** The next request to start, or null: id, method, address, and header names and values in turns; and its body. */
    @JvmStatic external fun takeHttp(handle: Long): Array<Any>?
    /** Requests that were started and that the script does not want any more. */
    @JvmStatic external fun cancelledHttp(handle: Long): IntArray
    @JvmStatic external fun finishHttp(handle: Long, id: Int, status: Int, headers: Array<String>, body: ByteArray, error: String)

    /** No request waits for an answer, and the script saw them all. */
    @JvmStatic external fun httpIdle(handle: Long): Boolean

    @JvmStatic external fun lastError(handle: Long): String
    /** What the script put in the clipboard with sys.Copy in the last step, or null. */
    @JvmStatic external fun copied(handle: Long): String?
    /**
     * The name of the file that the script asked to export in the last step, now
     * written in [path]; "" if it could not be written, null if it asked for none.
     */
    @JvmStatic external fun exported(handle: Long, path: String): String?
    /** A text field of the ui has the focus, so a phone shows its keyboard. */
    @JvmStatic external fun typing(handle: Long): Boolean
    @JvmStatic external fun quitRequested(handle: Long): Boolean
    @JvmStatic external fun configInt(handle: Long, key: Int): Int
    @JvmStatic external fun title(handle: Long): String
    /** Runtime errors of the run so far, one per line. */
    @JvmStatic external fun errors(handle: Long): String
}
