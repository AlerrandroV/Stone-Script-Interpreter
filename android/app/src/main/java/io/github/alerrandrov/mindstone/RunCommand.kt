package io.github.alerrandrov.mindstone

/** What follows `mindstone run` in the terminal, with the same rules as `mindstone` on a PC. */
class RunCommand private constructor(
    val file: String,
    val args: List<String>,
    /** Without a screen: what it prints goes to the terminal. */
    val text: Boolean,
    /** The folder `file` works in; null for the project's own. */
    val folder: String?,
) {
    companion object {
        private const val USAGE = "uso: mindstone run [--text] [--files PASTA] ARQUIVO [ARGUMENTOS]"

        /** Throws [ProjectException] with what is wrong. */
        fun parse(words: List<String>): RunCommand {
            val names = ArrayList<String>()
            var text = false
            var folder: String? = null
            var plain = false
            val left = words.iterator()
            while (left.hasNext()) {
                val word = left.next()
                when {
                    plain || !word.startsWith("-") || word == "-" -> names += word
                    word == "--" -> plain = true
                    word == "--text" -> text = true
                    word == "--files" -> folder = if (left.hasNext()) left.next() else throw ProjectException("--files precisa de uma pasta")
                    else -> throw ProjectException("opção desconhecida: $word (para o script, escreva depois de --)")
                }
            }
            if (names.isEmpty()) throw ProjectException(USAGE)
            return RunCommand(names[0], names.drop(1), text, folder)
        }
    }
}
