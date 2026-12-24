package io.github.alerrandrov.mindstone

/** Splits a line into words as the shell does: '...', "..." and \\ keep spaces. */
fun splitWords(line: String): List<String> {
    val words = mutableListOf<String>()
    var word: StringBuilder? = null
    var quote = ' '
    var i = 0
    while (i < line.length) {
        val c = line[i++]
        when {
            quote == ' ' && c.isWhitespace() -> {
                word?.let { words.add(it.toString()) }
                word = null
                continue
            }
            quote == ' ' && (c == '\'' || c == '"') -> quote = c
            c == quote -> quote = ' '
            c == '\\' && i < line.length && (quote == ' ' || (quote == '"' && line[i] in "\"\\$`")) -> {
                word = (word ?: StringBuilder()).append(line[i++])
                continue
            }
            else -> {
                word = (word ?: StringBuilder()).append(c)
                continue
            }
        }
        if (word == null) word = StringBuilder()  // '' is a word, too
    }
    word?.let { words.add(it.toString()) }
    return words
}

/** One word for the shell, whatever is in it. */
fun shellQuote(s: String) = "'" + s.replace("'", "'\\''") + "'"
