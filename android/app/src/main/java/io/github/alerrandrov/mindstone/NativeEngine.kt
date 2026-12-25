package io.github.alerrandrov.mindstone

/** Bridge to the C++ interpreter (app/src/main/cpp/mindstone_jni.cpp). */
object NativeEngine {
    init {
        System.loadLibrary("mindstone_jni")
    }

    // configInt keys; keep in sync with mindstone_jni.cpp.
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
     * can be renamed; without it, by the full path.
     */
    @JvmStatic external fun create(path: String, projectDir: String, storageDir: String, storageBase: String?,
                                   globalPackages: String): Long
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
    /** Fills [out] with the next stereo samples, 44,100 a second. */
    @JvmStatic external fun mix(handle: Long, out: ShortArray)

    @JvmStatic external fun lastError(handle: Long): String
    @JvmStatic external fun quitRequested(handle: Long): Boolean
    @JvmStatic external fun configInt(handle: Long, key: Int): Int
    @JvmStatic external fun title(handle: Long): String
    @JvmStatic external fun check(source: String): String
    /** The same for a Lua module (the column is always 0). */
    @JvmStatic external fun checkLua(source: String): String
    /** Runtime errors of the run so far, one per line. */
    @JvmStatic external fun errors(handle: Long): String

    // The StoneScript console (stone::Repl).
    @JvmStatic external fun replCreate(projectDir: String, storageDir: String, storageBase: String?,
                                       globalPackages: String): Long
    @JvmStatic external fun replDestroy(handle: Long)
    /** Returns {output, command (".run", ".clear", ".quit" or ""), argument, next prompt}. */
    @JvmStatic external fun replFeed(handle: Long, line: String): Array<String>
    @JvmStatic external fun replHelp(): String

    /**
     * `mindstone pkg ARGS`, with packages in projectDir/packages (or
     * globalDir with -g). Blocks while downloading: call it off the main
     * thread. Returns {exit status, output, errors}.
     */
    @JvmStatic external fun pkg(args: Array<String>, projectDir: String, globalDir: String, indexUrl: String?,
                                fetcher: HttpFetcher): Array<String>

    /**
     * `mindstone build`: makes [output] from [runtime], the APK of an
     * installed mindstone or the base of web pages. Makes the [key] if it
     * does not exist. Slow: call it off the main thread. Returns {exit
     * status, errors, problems as "file\tline\tcol\t1 if a warning\tmessage"}.
     */
    @JvmStatic external fun build(script: String, root: String, runtime: String, output: String, name: String,
                                  packageName: String, versionCode: Int, versionName: String, icon: String?,
                                  key: String, globalPackages: String): Array<String>
}

/** [col] counts UTF-8 bytes from 1, like the terminal tool's messages. */
data class Diagnostic(val line: Int, val col: Int, val message: String)

/** Converts a 1-based UTF-8 byte column into a 0-based index into [line]. */
fun byteColumnToIndex(line: CharSequence, byteCol: Int): Int {
    var bytes = 0
    var i = 0
    while (i < line.length && bytes < byteCol - 1) {
        val cp = Character.codePointAt(line, i)
        bytes += when {
            cp < 0x80 -> 1
            cp < 0x800 -> 2
            cp < 0x10000 -> 3
            else -> 4
        }
        i += Character.charCount(cp)
    }
    return i
}

/** Parses the "line\tcol\tmessage" lines produced by the native side. */
fun parseDiagnostics(text: String): List<Diagnostic> =
    text.lineSequence()
        .filter { it.isNotBlank() }
        .map { line ->
            val parts = line.split('\t', limit = 3)
            Diagnostic(
                parts[0].toIntOrNull() ?: 0,
                parts.getOrNull(1)?.toIntOrNull() ?: 0,
                parts.getOrElse(2) { "" },
            )
        }
        .toList()
