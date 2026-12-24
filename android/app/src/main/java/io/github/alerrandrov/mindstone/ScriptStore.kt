package io.github.alerrandrov.mindstone

import android.content.Context
import java.io.File

/**
 * Scripts live in the app's private storage. Names are restricted to what
 * `import` can refer to: letters, digits and underscores.
 */
class ScriptStore(private val context: Context) {
    val dir: File = File(context.filesDir, "scripts").apply { mkdirs() }
    val storageDir: File = File(context.filesDir, "storage").apply { mkdirs() }
    val globalPackages = File(context.filesDir, "packages")

    fun list(): List<File> =
        dir.listFiles { f -> f.isFile && f.extension.lowercase() in EXTENSIONS }
            ?.sortedBy { it.name.lowercase() }
            ?: emptyList()

    fun file(name: String) = File(dir, name)

    fun read(name: String): String = file(name).readText()

    /** Writes through a temporary file so a crash never leaves half a script. */
    fun write(name: String, text: String) {
        val target = file(name)
        val tmp = File(dir, ".$name.tmp")
        tmp.writeText(text)
        if (!tmp.renameTo(target)) {
            target.writeText(text)
            tmp.delete()
        }
    }

    fun exists(baseName: String) = EXTENSIONS.any { file("$baseName.$it").exists() }

    fun create(baseName: String, text: String, extension: String = "ss"): File {
        val f = file("$baseName.$extension")
        write(f.name, text)
        return f
    }

    fun rename(name: String, newBase: String): File {
        val from = file(name)
        val to = file("$newBase.${from.extension}")
        from.renameTo(to)
        return to
    }

    fun duplicate(name: String): File {
        val base = uniqueBase(baseName(name) + "_copia")
        return create(base, read(name), file(name).extension)
    }

    fun delete(name: String) {
        file(name).delete()
    }

    /** "base", or "base_2", "base_3"... if taken. */
    fun uniqueBase(base: String): String {
        if (!exists(base)) return base
        var n = 2
        while (exists("${base}_$n")) n++
        return "${base}_$n"
    }

    /** Copies the bundled examples once, without overwriting user files. */
    fun installExamples() {
        val prefs = context.getSharedPreferences("mindstone", Context.MODE_PRIVATE)
        if (prefs.getBoolean(EXAMPLES_FLAG, false)) return
        val assets = context.assets
        for (asset in assets.list("examples").orEmpty()) {
            val target = file(asset)
            if (target.exists()) continue
            assets.open("examples/$asset").use { input -> target.outputStream().use { input.copyTo(it) } }
        }
        prefs.edit().putBoolean(EXAMPLES_FLAG, true).apply()
    }

    companion object {
        val EXTENSIONS = setOf("ss", "txt", "stone", "lua")

        fun isLua(name: String) = name.endsWith(".lua", ignoreCase = true)
        private val NAME = Regex("[A-Za-z0-9_]{1,60}")
        private const val EXAMPLES_FLAG = "examples_installed_v1"

        fun isValidBase(name: String) = NAME.matches(name)

        fun baseName(fileName: String) = fileName.substringBeforeLast('.')

        /** Turns any file name into a valid base name. */
        fun sanitize(fileName: String): String {
            val cleaned = baseName(fileName).replace(Regex("[^A-Za-z0-9_]"), "_").trim('_')
            return cleaned.ifEmpty { "script" }.take(60)
        }

        const val TEMPLATE = "// Novo script\n" +
            "config.title = \"Meu jogo\"\n" +
            "config.width = 40\n" +
            "config.height = 20\n" +
            "\n" +
            ">`2,2,#cyan,Olá, mundo!\n" +
            ">`2,4,Frame @time@\n"

        /** A new Lua module, used from StoneScript with lua.Import("name"). */
        fun luaTemplate(base: String) = "-- Módulo Lua. Num script StoneScript:\n" +
            "--   var $base = lua.Import(\"$base\")\n" +
            "--   >`2,2,@$base.saudacao(\"Ana\")@\n" +
            "local M = {}\n" +
            "\n" +
            "function M.saudacao(nome)\n" +
            "  return \"Olá, \" .. nome .. \"!\"\n" +
            "end\n" +
            "\n" +
            "-- stone.x lê e muda as variáveis do script que chamou;\n" +
            "-- stone.F(1) chama as funções dele.\n" +
            "\n" +
            "return M\n"
    }
}
