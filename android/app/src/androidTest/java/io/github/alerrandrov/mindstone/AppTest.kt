package io.github.alerrandrov.mindstone

import android.content.Context
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.Color
import android.os.Build
import android.os.SystemClock
import android.view.InputDevice
import android.view.InputEvent
import android.view.KeyCharacterMap
import android.view.KeyEvent
import android.view.MotionEvent
import android.widget.EditText
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import androidx.test.uiautomator.By
import androidx.test.uiautomator.BySelector
import androidx.test.uiautomator.UiDevice
import androidx.test.uiautomator.UiObject2
import androidx.test.uiautomator.Until
import org.junit.After
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Assert.fail
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File
import java.util.regex.Pattern

/** Games, input, console and terminal. */
@RunWith(AndroidJUnit4::class)
class AppTest : UiTest() {
    // --------------------------------------------------------------- tests

    @Test
    fun listShowsExamplesAndCreatesAScript() {
        launch(MainActivity::class.java)
        find(By.text("hello.ss"), "exemplo hello.ss")
        find(By.text("snake.ss"), "exemplo snake.ss")
        shot("01-lista")

        find(action("Novo"), "botão Novo").click()
        find(By.text("Novo script"), "diálogo de novo script")
        shot("02-novo-script")
        find(By.res("android:id/button1"), "botão OK").click()

        find(By.textStartsWith("✓"), "editor sem erros")
        val editor = find(By.clazz(EditText::class.java), "editor")
        assertTrue("template missing: ${editor.text}", editor.text.contains("Olá, mundo"))
        shot("03-editor-novo")
    }

    @Test
    fun editorReportsErrorsAndUndoes() {
        writeScript("teste", "var x = 1\n>`0,0,@x@\n")
        launch(ProjectActivity::class.java, "project" to "Teste", "file" to "teste.ss")
        find(By.textStartsWith("✓"), "editor sem erros")

        find(By.clazz(EditText::class.java), "editor").text = "?a < b < c\n  x()\n"
        find(By.textContains("comparisons cannot be chained"), "erro na barra de status")
        shot("04-editor-erro")

        find(By.desc("Desfazer"), "desfazer").click()
        find(By.textStartsWith("✓"), "sem erros depois de desfazer")
        val editor = find(By.clazz(EditText::class.java), "editor")
        assertTrue("undo did not restore the text: ${editor.text}", editor.text.contains("var x = 1"))

        find(By.text("?"), "símbolo ? na barra").click()
        waitFor("símbolo inserido") { find(By.clazz(EditText::class.java), "editor").text.contains("?") }
        shot("05-editor-simbolo")
    }

    @Test
    fun snakeRunsInLandscapeAndAnswersTheButtons() {
        play(example("snake"))
        waitFor("tela em paisagem") { device.displayWidth > device.displayHeight }
        SystemClock.sleep(1500)
        shot("06-cobrinha")
        assertPixels("placar-da-cobrinha", 6, yellow)

        assertFalse("on-screen buttons should be gone", device.hasObject(By.desc("▼")))
        device.pressKeyCode(KeyEvent.KEYCODE_DPAD_DOWN)
        SystemClock.sleep(800)
        assertTrue("the game closed after a key press", appIsRunning())
        shot("07-cobrinha-depois-da-seta")
    }

    @Test
    fun criptaDrawsTheCorridorAndAnswersTheController() {
        play(example("cripta"))
        waitFor("tela em paisagem") { device.displayWidth > device.displayHeight }
        SystemClock.sleep(2000)
        shot("12-cripta")
        // The green health bar and the cyan crystal of the weapon.
        assertPixels("barra-de-vida", 20) { r, g, b -> r < 120 && g > 190 && b in 80..150 }
        assertPixels("arma", 10) { r, g, b -> r < 120 && g > 190 && b > 230 }

        // Walk forward with the left stick and fire with R2.
        gamepadAxes(MotionEvent.AXIS_Y to -1f, MotionEvent.AXIS_RTRIGGER to 1f)
        SystemClock.sleep(1200)
        gamepadAxes(MotionEvent.AXIS_Y to 0f, MotionEvent.AXIS_RTRIGGER to 0f)
        SystemClock.sleep(300)
        assertTrue("the game closed while playing", appIsRunning())
        shot("13-cripta-andando")
    }

    @Test
    fun verticalGameRotatesToPortrait() {
        writeScript(
            "vertical",
            "config.orientation = vertical\nconfig.width = 20\nconfig.height = 30\n" +
                "config.background = #203040\n>`2,2,#ffff00,EM PE\n",
        )
        play(scriptFile("vertical"))
        waitFor("tela em retrato") { device.displayHeight > device.displayWidth }
        SystemClock.sleep(1000)
        shot("08-jogo-vertical")
        assertPixels("texto-em-retrato", 6, yellow)
    }

    @Test
    fun runtimeErrorIsShownWhileTheGameKeepsRunning() {
        writeScript("erro", ">`1,1,#ffff00,antes do erro\nBoom()\n")
        play(scriptFile("erro"))
        SystemClock.sleep(2000)
        assertTrue("the app closed on a script error", appIsRunning())
        shot("09-erro-de-execucao")
        assertPixels("mensagem-de-erro", 6) { r, g, b -> r > 200 && g in 60..150 && b in 60..150 }
    }

    @Test
    fun syntaxErrorShowsADialogInsteadOfRunning() {
        writeScript("sintaxe", "?a < b < c\n  x()\n")
        play(scriptFile("sintaxe"))
        find(By.text("Não foi possível rodar"), "diálogo de erro de sintaxe")
        shot("10-erro-de-sintaxe")
        find(By.res("android:id/button1"), "botão OK").click()
    }

    @Test
    fun keyboardKeysAndTextReachTheScript() {
        writeScript("teclado", "?keyboard.Pressed(k) & keyboard.text = k\n  loc.Leave()\n>`1,1,#ffff00,aperte K\n")
        play(scriptFile("teclado"))
        SystemClock.sleep(1000)
        device.pressKeyCode(KeyEvent.KEYCODE_K)
        assertGameCloses("keyboard.Pressed(k) / keyboard.text did not see the K key")
    }

    @Test
    fun gamepadButtonReachesTheScript() {
        writeScript(
            "controle",
            "?gamepad.Pressed(cross) & gamepad.connected & key = primaryBegin\n  loc.Leave()\n>`1,1,#ffff00,aperte X\n",
        )
        play(scriptFile("controle"))
        SystemClock.sleep(1000)
        gamepadButton(KeyEvent.KEYCODE_BUTTON_A)
        assertGameCloses("the cross button did not reach gamepad.Pressed(cross) and key")
    }

    @Test
    fun gamepadStickReachesTheScript() {
        writeScript("analogico", "?gamepad.lx > 0.5 & key = right\n  loc.Leave()\n>`1,1,#ffff00,analogico\n")
        play(scriptFile("analogico"))
        SystemClock.sleep(1000)
        gamepadAxes(MotionEvent.AXIS_X to 1f)
        assertGameCloses("the left stick did not reach gamepad.lx and the right action")
    }

    @Test
    fun touchReachesTheScript() {
        // Leaves when a tap lands on the left half and then on the right half
        // of the grid, which also checks the cell coordinates.
        writeScript(
            "toque",
            "var lados = 0\n" +
                "?touch.Released() & sys.isMobile & lados = 0 & input.x < screen.w / 2\n  lados = 1\n" +
                "?touch.Released() & lados = 1 & touch.x > screen.w / 2 & input.y >= 0\n  loc.Leave()\n" +
                ">`1,1,#ffff00,toque @lados@\n",
        )
        play(scriptFile("toque"))
        SystemClock.sleep(1000)
        val y = device.displayHeight / 2
        device.click(device.displayWidth / 2 - device.displayWidth / 8, y)
        SystemClock.sleep(500)
        assertTrue("the first tap closed the game", appIsRunning())
        device.click(device.displayWidth / 2 + device.displayWidth / 8, y)
        assertGameCloses("the taps did not reach touch and input")
    }

    /** A mouse event at screen pixel (x, y), as a USB or Bluetooth mouse sends it. */
    private fun mouse(action: Int, x: Int, y: Int, buttons: Int = 0, scroll: Float = 0f) {
        val now = SystemClock.uptimeMillis()
        // A gesture's events share the down time, or the dispatcher drops them.
        if (action == MotionEvent.ACTION_DOWN) mouseDownTime = now
        val downTime = if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_UP) mouseDownTime else now
        val props = arrayOf(MotionEvent.PointerProperties().apply { id = 0; toolType = MotionEvent.TOOL_TYPE_MOUSE })
        val coords = arrayOf(MotionEvent.PointerCoords().apply {
            this.x = x.toFloat()
            this.y = y.toFloat()
            if (scroll != 0f) setAxisValue(MotionEvent.AXIS_VSCROLL, scroll)
        })
        val event = MotionEvent.obtain(downTime, now, action, 1, props, coords, 0, buttons, 1f, 1f,
            0, 0, InputDevice.SOURCE_MOUSE, 0)
        inject(event)
        event.recycle()
    }

    private var mouseDownTime = 0L

    @Test
    fun mouseReachesTheScript() {
        // Hover and wheel on the left half, then a right click on the right
        // half that must not count as a touch. It leaves when the button is
        // let go, so the window is still there for the whole click.
        writeScript(
            "rato",
            "var etapa = 0\n" +
                "?etapa = 0 & mouse.present & mouse.wheel > 0 & mouse.x < screen.w / 2\n  etapa = 1\n" +
                "?etapa = 1 & mouse.Released(\"right\") & mouse.x > screen.w / 2 & touch.count = 0\n  loc.Leave()\n" +
                ">`1,1,#ffff00,mouse @etapa@\n",
        )
        play(scriptFile("rato"))
        SystemClock.sleep(1000)
        val y = device.displayHeight / 2
        val left = device.displayWidth / 2 - device.displayWidth / 8
        val right = device.displayWidth / 2 + device.displayWidth / 8
        mouse(MotionEvent.ACTION_HOVER_ENTER, left, y)
        mouse(MotionEvent.ACTION_HOVER_MOVE, left, y)
        mouse(MotionEvent.ACTION_SCROLL, left, y, scroll = 1f)
        SystemClock.sleep(500)
        assertTrue("the wheel closed the game", appIsRunning())
        mouse(MotionEvent.ACTION_HOVER_MOVE, right, y)
        mouse(MotionEvent.ACTION_HOVER_EXIT, right, y)
        mouse(MotionEvent.ACTION_DOWN, right, y, MotionEvent.BUTTON_SECONDARY)
        SystemClock.sleep(100)
        mouse(MotionEvent.ACTION_UP, right, y)
        assertGameCloses("the hover, wheel and right click did not reach mouse")
    }

    @Test
    fun escapeAndPsButtonLeaveTheGame() {
        writeScript("parado", ">`1,1,#ffff00,parado\n")
        play(scriptFile("parado"))
        SystemClock.sleep(800)
        device.pressKeyCode(KeyEvent.KEYCODE_ESCAPE)
        assertGameCloses("Esc did not leave the game")

        play(scriptFile("parado"))
        SystemClock.sleep(800)
        gamepadButton(KeyEvent.KEYCODE_BUTTON_MODE)
        assertGameCloses("the PS button did not leave the game")
    }

    @Test
    fun editorTabIndentsAndCtrlZUndoes() {
        val original = "var x = 1"
        writeScript("tab", "$original\n")
        launch(ProjectActivity::class.java, "project" to "Teste", "file" to "tab.ss")
        find(By.textStartsWith("✓"), "editor sem erros")
        find(By.clazz(EditText::class.java), "editor").click()
        SystemClock.sleep(300)
        device.pressKeyCode(KeyEvent.KEYCODE_TAB)
        waitFor("dois espaços inseridos pelo Tab") {
            find(By.clazz(EditText::class.java), "editor").text.replace("\n", "").length == original.length + 2
        }
        shot("11-editor-tab")
        device.pressKeyCode(KeyEvent.KEYCODE_Z, KeyEvent.META_CTRL_ON or KeyEvent.META_CTRL_LEFT_ON)
        waitFor("Ctrl+Z desfez o Tab") {
            find(By.clazz(EditText::class.java), "editor").text.replace("\n", "") == original
        }
    }

    @Test
    fun locLeaveClosesTheGame() {
        // Leaves on Enter, so a slow emulator cannot close the game before
        // the test has seen it open.
        writeScript("sair", ">`1,1,saindo\n?keyboard.Pressed(enter)\n  loc.Leave()\n")
        play(scriptFile("sair"))
        device.pressEnter()
        assertTrue("loc.Leave() did not close the game", device.wait(Until.gone(By.pkg(pkg)), TIMEOUT))
    }
    // The terminal still starts in the loose scripts' folder.
    private fun writeLegacy(name: String, text: String) = ScriptStore(context).write("$name.ss", text)

    /** Types a line in the visible console or terminal and sends it. */
    private fun typeLine(line: String) {
        val input = find(By.clazz(EditText::class.java), "linha de comando")
        input.click()
        input.text = line
        device.pressEnter()
    }

    private fun tab(label: String) = find(action(label), "aba $label").click()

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
        writeLegacy("ola", ">`1,1,#ffff00,ola\n")
        writeLegacy("quebrado", "?a < b < c\n  x()\n")
        launch(ToolsActivity::class.java)
        tab("Terminal")
        find(By.textContains("pasta dos scripts"), "boas-vindas do terminal")
        typeLine("echo soma_\$((20 + 22))")
        find(By.textContains("soma_42"), "saída do shell")
        typeLine("ls")
        find(By.textContains("quebrado.ss"), "ls na pasta dos scripts")
        typeLine("mindstone check ola.ss")
        find(By.textContains("ola.ss: sem erros"), "mindstone check sem erros")
        typeLine("mindstone check quebrado.ss")
        find(By.textContains("quebrado.ss:1:"), "mindstone check com erro")
        typeLine("mkdir -p sub && cd sub")
        find(By.textContains("~/scripts/sub $"), "cd muda o prompt")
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
        launch(ToolsActivity::class.java)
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
    fun gameRunFromTheTerminalReportsToTheConsole() {
        writeLegacy("falha", ">`1,1,#ffff00,vai falhar\nBoom()\n")
        launch(ToolsActivity::class.java)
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

}
