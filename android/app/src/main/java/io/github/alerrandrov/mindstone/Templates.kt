package io.github.alerrandrov.mindstone

/** What new files start with. */
object Templates {
    const val GAME = "// Novo script\n" +
        "config.title = \"Meu jogo\"\n" +
        "config.width = 40\n" +
        "config.height = 20\n" +
        "\n" +
        ">`2,2,#cyan,Olá, mundo!\n" +
        ">`2,4,Frame @time@\n"

    /** A Lua module at [rel], used from StoneScript with lua.Import("path"). */
    fun lua(rel: String): String {
        val path = rel.substringBeforeLast('.')
        val name = path.substringAfterLast('/').replace(Regex("[^A-Za-z0-9_]"), "_")
            .let { if (it.first().isDigit()) "m$it" else it }
        return "-- Módulo Lua. Num script StoneScript:\n" +
            "--   var $name = lua.Import(\"$path\")\n" +
            "--   >`2,2,@$name.saudacao(\"Ana\")@\n" +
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
