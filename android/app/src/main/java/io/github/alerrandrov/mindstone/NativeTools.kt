package io.github.alerrandrov.mindstone

/** Bridge to the C++ tools of the IDE (app/src/main/cpp/tools_jni.cpp), which games do not have. */
object NativeTools {
    init {
        System.loadLibrary("mindstone_jni")
    }

    @JvmStatic external fun check(source: String): String
    /** The same for a Lua module (the column is always 0). */
    @JvmStatic external fun checkLua(source: String): String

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

    /**
     * `mindstone image`: a script that draws pictures of [width] x [height]
     * pixels (ARGB), the frames of a sequence, [chars] characters wide.
     * Slow: call it off the main thread. Returns {script, error}.
     */
    @JvmStatic external fun convertImages(frames: Array<IntArray>, width: Int, height: Int, name: String, chars: Int): Array<String>
    /** What that script shows: {width, height, then a pixel for each dot}. */
    @JvmStatic external fun previewImage(script: String): IntArray?
}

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
