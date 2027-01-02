package io.github.alerrandrov.mindstone

import android.content.Context
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.Color
import android.net.LocalSocket
import android.net.LocalSocketAddress
import android.os.Build
import android.os.SystemClock
import android.view.InputDevice
import android.view.InputEvent
import android.view.KeyCharacterMap
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.inputmethod.EditorInfo
import android.widget.EditText
import androidx.core.view.children
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import androidx.test.uiautomator.By
import androidx.test.uiautomator.BySelector
import androidx.test.uiautomator.UiDevice
import androidx.test.uiautomator.UiObject2
import androidx.test.uiautomator.Until
import com.termux.view.TerminalView
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Assert.fail
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File
import java.util.regex.Pattern

/** The console and the terminal, in and out of a project. */
@RunWith(AndroidJUnit4::class)
class ToolsTest : UiTest() {
    /** Types a line in the visible console or terminal and sends it. */
    private fun typeLine(line: String) {
        val input = find(By.clazz(EditText::class.java), "linha de comando")
        input.click()
        input.text = line
        device.pressEnter()
    }

    private fun tab(label: String) = tap(action(label), "aba $label")

    @Test
    fun consoleEvaluatesStoneScript() {
        launch(ToolsActivity::class.java)
        find(By.textContains("console StoneScript"), "boas-vindas do console")
        typeLine("var resposta = 6 * 7")
        typeLine("resposta + 1000")
        find(By.textContains("1042"), "valor da expressão")
        typeLine("?resposta > 40")
        typeLine("  >grande_demais")
        typeLine("")
        find(By.textContains("grande_demais"), "print dentro do bloco")
        typeLine("NaoExiste()")
        find(By.textContains("unknown function"), "erro no console")
        typeLine(".lua string.rep('ab', 3) .. stone.resposta")
        find(By.textContains("ababab42"), "Lua no console")
        shot("16-console")
    }

    @Test
    fun terminalRunsShellAndMindstoneCommands() {
        open(project("P", "ola.ss" to ">`1,1,#ffff00,ola\n", "quebrado.ss" to "?a < b < c\n  x()\n"))
        tab("Terminal")
        find(By.textContains("Terminal do Android"), "boas-vindas do terminal")
        typeLine("echo soma_\$((20 + 22))")
        find(By.textContains("soma_42"), "saída do shell")
        typeLine("ls")
        find(By.textContains("quebrado.ss"), "ls na pasta do projeto")
        typeLine("mindstone check ola.ss")
        find(By.textContains("ola.ss: sem erros"), "mindstone check sem erros")
        typeLine("mindstone check quebrado.ss")
        find(By.textContains("quebrado.ss:1:"), "mindstone check com erro")
        typeLine("mkdir -p sub && cd sub")
        find(By.textContains("~/projects/P/sub $"), "cd muda o prompt")
        shot("17-terminal")
    }

    @Test
    fun packagesInstallFromAnIndexAndImport() {
        // A local index, like registry/ in the repository.
        val reg = File(context.filesDir, "registro-teste").apply { deleteRecursively() }
        val texto = "func Repetir(s, n)\n  var r = \"\"\n  for i = 1 .. n\n    r = r + s\n  return r\n"
        val caixa = "var texto = import texto\nfunc Topo(n)\n  return \"+\" + texto.Repetir(\"-\", n - 2) + \"+\"\n"
        File(reg, "texto").mkdirs()
        File(reg, "caixa").mkdirs()
        File(reg, "texto/main.ss").writeText(texto)
        File(reg, "caixa/main.ss").writeText(caixa)
        fun sha(s: String) = java.security.MessageDigest.getInstance("SHA-256").digest(s.toByteArray())
            .joinToString("") { "%02x".format(it) }
        File(reg, "index.txt").writeText(
            "format = 1\n[texto 1.0.0]\nfile = main.ss texto/main.ss ${sha(texto)}\n" +
                "[caixa 1.0.0]\ndescription = Molduras\ndepends = texto\nfile = main.ss caixa/main.ss ${sha(caixa)}\n"
        )
        open(project("P"))
        tab("Terminal")
        typeLine("mindstone pkg --index ~/registro-teste/index.txt search")
        find(By.textContains("caixa 1.0.0  Molduras"), "pkg search")
        typeLine("mindstone pkg --index ~/registro-teste/index.txt install caixa")
        find(By.textContains("instalado texto 1.0.0"), "pkg install com dependência")
        typeLine("cat packages.cfg")
        find(By.textContains("caixa@1.0.0"), "packages.cfg")
        shot("19-pacotes")
        tab("Console")
        typeLine("var caixa = import caixa")
        typeLine("caixa.Topo(8)")
        find(By.textContains("\"+------+\""), "pacote importado no console")
        reg.deleteRecursively()
    }

    @Test
    fun gitInTheTerminal() {
        GitAuthor("Ana", "ana@example.com").save(context.filesDir)
        val p = project("P", "main.ss" to "um\n", "sub/a.ss" to "antes\n")
        open(p)
        tab("Terminal")
        prompt("/P")
        typeLine("git status")
        find(By.textContains("comece em Versões"), "projeto sem histórico")
        Versions(store, p).start()
        typeLine("git status")
        find(By.textContains("novo:    sub/a.ss"), "git status")
        typeLine("git commit -m \"Do terminal\"")
        find(By.textContains("salva, com 3 arquivo(s)"), "git commit")
        typeLine("clear")
        typeLine("git log")
        find(By.textContains("Do terminal"), "git log")
        typeLine("cd sub")
        prompt("/P/sub")
        p.file("sub/a.ss").writeText("depois\n")
        typeLine("git diff a.ss")
        find(By.textContains("+ depois"), "git diff")
        assertTrue("the line of the change", device.hasObject(By.textContains("@ linha 1")))
        shot("20-git-no-terminal")
        typeLine("git restore a.ss")
        find(By.textContains("sub/a.ss está como na última versão"), "git restore")
        assertEquals("antes\n", p.read("sub/a.ss"))
        p.createFile("sub/novo.ss", "só aqui")
        typeLine("git restore novo.ss")
        find(By.textContains("rm novo.ss"), "arquivo novo não é apagado")
        assertEquals("só aqui", p.read("sub/novo.ss"))
        typeLine("git push")
        find(By.textContains("não está no GitHub"), "projeto só daqui")
        typeLine("clear")
        typeLine("git rebase")
        find(By.textContains("só estes comandos"), "comando que não existe")
    }

    @Test
    fun gameRunFromTheTerminalReportsToTheConsole() {
        open(project("P", "falha.ss" to ">`1,1,#ffff00,vai falhar\nBoom()\n"))
        tab("Terminal")
        typeLine("mindstone run falha.ss")
        SystemClock.sleep(1500)
        assertTrue("the game did not open", appIsRunning())
        device.pressBack()
        tab("Console")
        find(By.textContains("falha.ss terminou com"), "relatório do jogo no console")
        find(By.textContains("Boom"), "erro do jogo no console")
        shot("18-console-relatorio")
    }

    @Test
    fun aTextProgramTakesArgumentsAndWorksInTheFolderGiven() {
        val p = project("P", "soma.ss" to """
            var total = 0
            for a : sys.args
              total = total + int.Parse(a)
            file.Write("total.txt", total)
            >`1,1,#red,total é @total@
            Boom()
        """.trimIndent())
        open(p)
        tab("Terminal")
        typeLine("mindstone run --text --files . soma.ss 20 -- 25 -3")
        find(By.textContains("total é 42"), "o que o programa escreveu")
        find(By.textContains("Boom"), "o erro do programa")
        assertEquals("42", p.file("total.txt").readText())
        typeLine("mindstone run --text soma.ss 1")
        waitFor("sem --files, nos dados do projeto") { File(p.saves, "files/total.txt").isFile }
        assertEquals("42", p.file("total.txt").readText())
    }

    @Test
    fun aTextProgramReadsWhatIsTyped() {
        open(project("P", "conversa.ss" to """
            var nome = sys.ReadLine("Nome? ")
            >Oi, @nome@!
            var vazia = sys.ReadLine("Mais? ")
            >tamanho @string.Size(vazia)@
            var nada = sys.ReadLine("Espera ")
            >nunca chega aqui
        """.trimIndent()))
        tab("Terminal")
        prompt("/P")
        typeLine("mindstone run --text conversa.ss")
        find(By.textContains("Nome? "), "a pergunta, com o programa rodando")
        typeLine("Zoé 😀")
        find(By.textContains("Nome? Zoé 😀\nOi, Zoé 😀!\nMais? "), "a resposta e a outra pergunta")
        typeLine("")
        find(By.textContains("tamanho 0\nEspera "), "a linha vazia")
        shot("33-terminal-conversa")
        tap(action("^C"), "^C")
        prompt("/P")
        assertFalse(device.hasObject(By.textContains("nunca chega aqui")))
        typeLine("echo livre_\$((20 + 22))")
        find(By.textContains("livre_42"), "o terminal de volta")
    }

    /** The permission cannot be taken back without closing the app, so the emulator keeps it. */
    @Test
    fun thePhonesFilesAreReachedWithPermission() {
        val name = "mindstone-teste-${SystemClock.uptimeMillis()}.txt"
        device.executeShellCommand("touch /sdcard/Download/$name")
        open(project("P"))
        tab("Terminal")
        prompt("/P")
        if (!SharedFiles.allowed(context)) {
            typeLine("cd /sdcard/Download")
            find(By.textContains("para liberar: mindstone storage"), "a dica")
            typeLine("mindstone storage")
            waitFor("a pergunta do Android") { frontActivity() == null }
            shot("34-permissao-de-arquivos")
            if (Build.VERSION.SDK_INT >= 30) {
                device.executeShellCommand("appops set --uid $pkg MANAGE_EXTERNAL_STORAGE allow")
                device.pressBack()
            } else {
                // Android 7 does not let Back close this question.
                tap(By.res(Pattern.compile(".*:id/permission_allow_button")), "Permitir")
            }
            find(By.textContains("os arquivos do celular estão em /sdcard"), "o acesso liberado")
        }
        typeLine("ls /sdcard/Download/")
        find(By.textContains(name), "um arquivo que não é do app")
        typeLine("echo daqui > /sdcard/Download/$name && cat /sdcard/Download/$name")
        find(By.textContains("\ndaqui"), "gravar nele")
        shot("35-arquivos-do-celular")
        device.executeShellCommand("rm /sdcard/Download/$name")
    }

    /** Installs Python and others from Alpine's site: nothing else shows that Android lets them run. */
    @Test
    fun theTerminalIsALinuxWithPackages() {
        Linux.of(context).on = true
        val p = project("P", "a.txt" to "do projeto\n", "soma.py" to "print('python', 6 * 7)\n",
            "args.ss" to ">args @sys.args.Count()@ @file.Exists(\"a.txt\")@\n",
            "nome.ss" to "var nome = sys.ReadLine(\"Nome? \")\n>Oi, @nome@!\n", "quebrado.ss" to "?a < b < c\n  x()\n")
        open(p)
        tab("Terminal")
        shows("Alpine Linux 3.", "a saudação")
        shows("~/projects/P #", "o prompt na pasta do projeto")
        enter("cat /etc/alpine-release a.txt; echo uid_\$(id -u); uname -s")
        shows("\ndo projeto\nuid_0\nLinux\n", "programas do Alpine na pasta do projeto")
        enter("test -t 1 && echo \"terminal \$TERM\"; stty size")
        shows("terminal xterm-256color\n${size()}\n", "um terminal de verdade, com o tamanho da tela")
        // proot makes a hard link out of hidden files, which must not stay in a project.
        enter("ln a.txt b.txt; echo um > /tmp/x; ln /tmp/x /tmp/y && cat /tmp/y; ls -A | grep -c l2s")
        shows("not permitted\num\n0\n", "um arquivo com dois nomes")
        shot("36-terminal-linux")

        // The keys of the bar, and Tab and Ctrl+C.
        type("cat so")
        tap(action("TAB"), "TAB")
        shows("cat soma.py", "o Tab completa o nome")
        tap(action("^C"), "^C")
        enter("sleep 4321")
        waitFor("o sleep rodando") { "sleep" in processes() }
        tap(action("CTRL"), "CTRL")
        type("c")
        waitFor("o sleep encerrado") { "sleep" !in processes() }
        enter("echo \"saiu \$?\"")
        shows("saiu 130", "o mesmo shell depois do Ctrl+C")

        // The app's commands, which now work with | and && too.
        enter("clear; mindstone run --text --files . args.ss um dois | tr a-z A-Z")
        shows("ARGS 2 TRUE", "o mindstone na mesma pasta, com |")
        enter("cd /etc && mindstone check /root/projects/P/args.ss; cd -")
        shows("args.ss: sem erros", "um caminho de dentro do Linux")
        enter("mindstone check quebrado.ss || echo \"falhou \$?\"")
        shows("falhou 1", "o resultado do comando")
        enter("mindstone run --text nome.ss")
        shows("\nNome?\n", "a pergunta")
        enter("Zoé")
        shows("Oi, Zoé!", "a resposta")
        enter("git status")
        shows("comece em Versões", "o git do app, sem o do Alpine")

        enter("clear; apk add python3 git nano && python3 soma.py")
        shows("python 42", "Python instalado e rodando", 240_000)
        enter("git init -q r && git -C r -c user.name=Ana -c user.email=ana@example.com commit -q --allow-empty -m oi; " +
            "git --no-pager -C r log --format=veio_%s; find r -type l | wc -l")
        shows("veio_oi\n0\n", "o git do Alpine, sem deixar links no projeto")
        enter("wget -q -O site.txt https://dl-cdn.alpinelinux.org/alpine/MIRRORS.txt && wc -l < site.txt")
        waitFor("o wget do Alpine, com HTTPS") { p.file("site.txt").length() > 0 }
        enter("nano a.txt")
        shows("GNU nano", "um programa de tela cheia")
        shot("37-terminal-nano")
        tap(action("CTRL"), "CTRL")
        type("x")
        waitFor("o nano fechado") { "GNU nano" !in screenText() }
        val before = linuxView()!!.mTermSession
        enter("exit")
        waitFor("o exit abre outro") { linuxView()?.mTermSession !== before }
        shows("~/projects/P #", "o prompt do outro")

        enter("mindstone run args.ss")
        waitFor("o jogo na tela") { (frontActivity() as? GameActivity)?.hasWindowFocus() == true }
        device.pressBack()
        // The keyboard of the terminal may still be closing, and take the first one.
        SystemClock.sleep(2_000)
        if (frontActivity() is GameActivity) device.pressBack()
        waitFor("o terminal de volta") { linuxView() != null }
        enter("mindstone console")
        find(By.textContains("console StoneScript"), "a aba do console")
    }

    @Test
    fun theLinuxStartsOverAndTheSimpleTerminalTakesItsPlace() {
        Linux.of(context).on = true
        val p = project("P", "a.txt" to "meu\n")
        open(p)
        tab("Terminal")
        shows("~/projects/P #", "o Linux pronto")
        enter("touch /root/marca; echo feito_\$?")
        shows("feito_0", "um arquivo do Linux")
        menu(context.getString(R.string.reset_linux))
        find(By.textStartsWith("Apagar os programas"), "a pergunta")
        tap(By.res("android:id/button1"), "Refazer")
        waitFor("outro Linux") { Linux.of(context).installed && !File(context.filesDir, "linux/alpine/root/marca").exists() }
        assertEquals("meu\n", p.read("a.txt"))
        shows("~/projects/P #", "o terminal de volta")
        enter("cat /etc/resolv.conf")
        shows("nameserver ", "a internet do Linux novo")

        // Anyone may knock at the app's socket, and leave.
        repeat(20) { LocalSocket().run { connect(LocalSocketAddress("${context.packageName}.terminal")); close() } }
        enter("mindstone version")
        shows("(Android)", "o app ainda responde")

        menu(context.getString(R.string.simple_terminal))
        find(By.textContains("Terminal do Android"), "o terminal simples")
        prompt("/P")
        menu(context.getString(R.string.simple_terminal))
        shows("~/projects/P #", "o Linux de novo")
    }

    private fun processes() = device.executeShellCommand(if (Build.VERSION.SDK_INT >= 26) "ps -A" else "ps")

    /** What the Linux shows, which is drawn, and not made of text views. */
    private fun screenText(): String {
        val view = linuxView()
        var text = ""
        InstrumentationRegistry.getInstrumentation().runOnMainSync {
            text = view?.mEmulator?.screen?.transcriptTextWithFullLinesJoined.orEmpty()
        }
        return text.lines().joinToString("\n") { it.trimEnd() } + "\n"
    }

    private fun size(): String {
        val emulator = linuxView()!!.mEmulator
        return "${emulator.mRows} ${emulator.mColumns}"
    }

    private fun linuxView(): TerminalView? {
        fun inside(v: View): TerminalView? =
            v as? TerminalView ?: (v as? ViewGroup)?.children?.firstNotNullOfOrNull(::inside)
        return frontActivity()?.window?.decorView?.let(::inside)
    }

    private fun shows(text: String, what: String, patience: Long = 30_000) {
        val end = SystemClock.uptimeMillis() + patience
        while (text !in screenText()) {
            if (SystemClock.uptimeMillis() > end) {
                shot("FALHA-terminal")
                fail("$what: \"$text\" não apareceu em:\n${screenText()}")
            }
            SystemClock.sleep(200)
        }
    }

    /** As the phone's keyboard does. */
    private fun type(text: String) {
        val view = linuxView()!!
        InstrumentationRegistry.getInstrumentation().runOnMainSync { view.onCreateInputConnection(EditorInfo()).commitText(text, 1) }
    }

    private fun enter(line: String) = type(line + "\n")

    private fun open(p: Project?) =
        if (p == null) launch(ToolsActivity::class.java) else launch(ToolsActivity::class.java, "project" to p.name)

    private fun prompt(end: String) = find(By.textContains("$end $"), "prompt em $end")

    /** On its side with the keyboard open, a phone must still show what was printed. */
    @Test
    fun sidewaysThereIsRoomForTheOutput() {
        open(project("P"))
        typeLine("\"resultado \" + 1042")
        find(By.textContains("resultado 1042"), "saída em pé")
        device.setOrientationLeft()
        waitFor("tela deitada") { device.displayWidth > device.displayHeight }
        tap(By.clazz(EditText::class.java), "linha de comando")
        SystemClock.sleep(1000)
        val output = find(By.textContains("resultado 1042"), "saída deitado")
        shot("31-console-deitado")
        assertTrue("only ${output.visibleBounds}", output.visibleBounds.height() > 40 * context.resources.displayMetrics.density)
        // The end of it: the last thing printed, not the first.
        val screen = frontActivity()!!
        var more = true
        instrumentation.runOnMainSync {
            val panel = generateSequence(screen.currentFocus!!.parent) { it.parent }.filterIsInstance<TermPanel>().first()
            more = panel.getChildAt(0).canScrollVertically(1)
        }
        assertFalse("the last line is hidden", more)
    }

    @Test
    fun buildFromTheTerminal() {
        val p = project("Meu jogo", "main.ss" to ">`1,1,oi\n")
        open(p)
        tab("Terminal")
        prompt("/Meu jogo")
        typeLine("mindstone build")
        find(By.textContains("gerado: ~/builds/Meu jogo/Meu_jogo-1.0.apk"), "apk gerado")
        find(By.textContains("Sem Lua: nenhum script usa."), "o que foi junto")
        assertEquals(1, p.gameInfo().versionCode)
        p.write("main.ss", "?1 < 2 < 3\n  >oi\n")
        typeLine("mindstone build")
        find(By.textContains("main.ss:1:"), "erro com a linha")
        shot("32-terminal-build")
        assertEquals(1, p.gameInfo().versionCode)
    }

    @Test
    fun buildWebFromTheTerminal() {
        open(project("P", "main.ss" to ">`1,1,oi\n"))
        tab("Terminal")
        prompt("/P")
        typeLine("mindstone build --web")
        find(By.textContains("gerado: ~/builds/P/P.html"), "página gerada")
    }

    @Test
    fun buildOutsideAProjectIsExplained() {
        open(null)
        tab("Terminal")
        prompt("/projects")
        typeLine("mindstone build")
        find(By.textContains("entre na pasta de um projeto"), "explicação")
        typeLine("mindstone build --nada")
        find(By.textContains("uso: mindstone build [--web]"), "uso")
    }

    @Test
    fun terminalStartsInTheProject() {
        val p = project("Ação 2")
        openProject(p)
        menu("Terminal")
        prompt("~/projects/Ação 2")
        typeLine("echo \"pasta:\$MINDSTONE_PROJECT\"")
        find(By.textContains("pasta:${p.dir.path}"), "MINDSTONE_PROJECT")
        shot("30-terminal-no-projeto")
    }

    @Test
    fun openingAnotherProjectChangesTheFolder() {
        open(project("A"))
        tab("Terminal")
        prompt("/A")
        open(project("Bê dois"))
        tab("Terminal")
        prompt("/Bê dois")
    }

    @Test
    fun aRunningCommandKeepsTheFolder() {
        open(project("A"))
        tab("Terminal")
        prompt("/A")
        typeLine("sleep 5")
        open(project("B"))
        tab("Terminal")
        prompt("/A")
    }

    @Test
    fun toolsWithoutAProjectStartInProjects() {
        open(null)
        tab("Terminal")
        prompt("~/projects")
    }

    @Test
    fun consoleImportsAProjectModule() {
        open(project("P", "sub/conta.ss" to "func Dobro(n)\n  return n * 2\n"))
        typeLine("var conta = import sub/conta")
        typeLine("conta.Dobro(521)")
        find(By.textContains("1042"), "módulo do projeto no console")
    }

    @Test
    fun changingProjectRestartsTheConsole() {
        open(project("A"))
        typeLine("var segredo = 5150")
        typeLine("segredo + 1")
        find(By.textContains("5151"), "variável no console")
        open(project("B"))
        find(By.textContains("console reiniciado no projeto B"), "aviso do console")
        typeLine(".clear")
        typeLine("\"valor \" + segredo")
        find(By.textContains("valor segredo"), "variável desconhecida no console")  // an unknown name is text
        assertFalse(device.hasObject(By.textContains("5150")))
    }

    @Test
    fun runFromTheTerminalUsesTheProjectSaves() {
        val p = project("Ação 2", "fases/um.ss" to "storage.Set(\"x\", 1)\n>`1,1,oi\n")
        open(p)
        tab("Terminal")
        prompt("Ação 2")
        typeLine("cd ..")
        prompt("~/projects")
        typeLine("mindstone run \"Ação 2/fases/um.ss\"")
        waitFor("o jogo salvou no projeto") { File(p.saves, "fases_um.ss.txt").isFile }
    }

    @Test
    fun editOpensAFileInASubfolder() {
        open(project("P", "sub/nota.txt" to "uma nota\n"))
        tab("Terminal")
        prompt("/P")
        typeLine("mindstone edit sub/nota.txt")
        find(By.text("nota.txt"), "aba do arquivo")
        waitFor("texto no editor") { editor().text.contains("uma nota") }
    }

    @Test
    fun packagesNeedAProject() {
        open(null)
        tab("Terminal")
        prompt("~/projects")
        typeLine("mindstone pkg install caixa")
        find(By.textContains("entre na pasta de um projeto"), "explicação do pkg fora de um projeto")
        assertFalse(File(store.root, "packages").exists())
    }
}
