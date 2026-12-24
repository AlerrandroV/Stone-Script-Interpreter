package io.github.alerrandrov.mindstone

import androidx.core.graphics.ColorUtils
import com.google.android.material.card.MaterialCardView
import android.widget.TextView
import android.view.ViewGroup
import android.view.View
import android.content.Intent
import android.net.Uri
import android.widget.EditText
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.uiautomator.By
import androidx.test.uiautomator.BySelector
import androidx.test.uiautomator.UiScrollable
import androidx.test.uiautomator.UiSelector
import androidx.test.uiautomator.Until
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File

/** The screen that makes the game. */
@RunWith(AndroidJUnit4::class)
class BuildScreenTest : UiTest() {
    private val keys get() = SigningKeys(context.filesDir)
    private val main = ">`1,1,oi\n"

    @Before
    fun nothingBuiltYet() = instrumentation.runOnMainSync {
        for (name in listOf("P", "Q")) Builds.forget(name)
    }

    private fun open(p: Project): BuildActivity {
        launch(BuildActivity::class.java, "project" to p.name)
        waitFor("tela Gerar jogo") { frontActivity() is BuildActivity }
        return frontActivity() as BuildActivity
    }

    private fun onScreen(work: BuildActivity.() -> Unit) {
        val screen = frontActivity() as BuildActivity
        instrumentation.runOnMainSync { screen.work() }
    }

    /** A field with this text; before Android 8 its label comes after it, and the keyboard may suggest the same word. */
    private fun field(text: String) = By.clazz(EditText::class.java).pkg(pkg).textStartsWith(text)

    /** Finds it further down too. */
    private fun reach(selector: BySelector, text: String, what: String) = run {
        if (!device.wait(Until.hasObject(selector), 3_000)) {
            UiScrollable(UiSelector().scrollable(true)).scrollIntoView(UiSelector().textContains(text))
        }
        find(selector, what)
    }

    private fun press(label: String) = reach(action(label), label, "botão $label").click()

    private fun build(result: String) {
        press("Gerar")
        waitFor("fim do build") { !Builds.running && store.root.isDirectory && !device.hasObject(By.text("Gerando…")) }
        reach(By.textContains(result), result, "resultado $result")
    }

    private fun type(label: Int, text: String) = onScreen {
        fun fields(v: android.view.View): List<EditText> = when (v) {
            is EditText -> listOf(v)
            is android.view.ViewGroup -> (0 until v.childCount).flatMap { fields(v.getChildAt(it)) }
            else -> emptyList()
        }
        fields(window.decorView)[label].setText(text)
    }

    @Test
    fun buildsAndOffersTheActions() {
        val p = project("P", "main.ss" to main)
        openProject(p)
        menu("Gerar jogo")
        find(By.text("Gerar jogo: P"), "título")
        shot("70-gerar")
        build("✓ P-1.0.apk")
        shot("71-gerado")
        for (label in listOf("Instalar", "Compartilhar", "Salvar")) reach(action(label), label, label)
        // Still there when coming back.
        open(p)
        reach(By.textContains("✓ P-1.0.apk"), "P-1.0.apk", "resultado ao voltar")
    }

    @Test
    fun remembersTheChoices() {
        val p = project("P", "main.ss" to main)
        open(p)
        type(0, "Masmorra")
        type(1, "2.5")
        press("Página web")
        waitFor("sem versão na página") { !device.hasObject(field("2.5")) }
        device.pressBack()
        waitFor("dados guardados") { p.gameInfo().version == "2.5" }
        assertEquals("Masmorra", p.gameInfo().name)
        open(p)
        find(field("Masmorra"), "nome")
        assertFalse(device.hasObject(By.text("Escolher imagem")))
        press("App Android")
        find(field("2.5"), "versão")
    }

    @Test
    fun errorOpensTheEditorAtTheLine() {
        val p = project("P", "main.ss" to "var u = import sub/util\n", "sub/util.ss" to "var a = 1\n\n?a < 2 < 3\n  >oi\n")
        openProject(p)
        menu("Gerar jogo")
        build("sub/util.ss, linha 3")
        shot("72-gerar-com-erro")
        assertFalse(device.hasObject(action("Instalar")))
        find(By.textContains("sub/util.ss, linha 3"), "erro").click()
        waitFor("editor") { frontActivity() is ProjectActivity }
        find(By.text("util.ss"), "aba do arquivo com erro")
        waitFor("cursor na linha 3") {
            val screen = frontActivity()
            var line = 0
            instrumentation.runOnMainSync { line = (screen?.currentFocus as? CodeEditor)?.cursorLine ?: 0 }
            line == 3
        }
    }

    @Test
    fun missingImportShowsAWarning() {
        open(project("P", "main.ss" to "?false\n  var x = import nada\n"))
        build("Aviso em main.ss, linha 2")
        reach(By.textContains("✓ P-1.0.apk"), "P-1.0.apk", "gerado mesmo assim")
    }

    @Test
    fun webHasNoInstall() {
        open(project("P", "main.ss" to main))
        press("Página web")
        build("✓ P.html")
        shot("73-pagina")
        reach(action("Compartilhar"), "Compartilhar", "compartilhar")
        assertFalse(device.hasObject(action("Instalar")))
        assertFalse("a page has no key", device.hasObject(By.textContains("chave de assinatura")))
    }

    @Test
    fun asksToBackUpTheKeyUntilSaved() {
        val p = project("P", "main.ss" to main)
        open(p)
        build("✓ P-1.0.apk")
        reach(By.textContains("Salve uma cópia da chave"), "Salve uma cópia da chave", "aviso da chave")
        press("Salvar cópia")
        find(By.text("Senha"), "senha")
        val fields = device.findObjects(By.clazz(EditText::class.java).pkg(pkg))
        assertTrue("found ${fields.size} fields", fields.size >= 2)
        val (first, second) = fields.takeLast(2)
        first.text = "senha-boa-1"
        second.text = "senha-boa-2"
        find(By.text("OK"), "OK").click()
        find(By.text("As senhas são diferentes"), "senhas diferentes")
        first.text = "1234567"
        second.text = "1234567"
        find(By.text("OK"), "OK").click()
        find(By.textContains("pelo menos 8 caracteres"), "senha curta")
        device.pressBack()
        device.pressBack()
        open(p)
        reach(By.textContains("Salve uma cópia da chave"), "Salve uma cópia da chave", "o aviso continua")
        keys.markBackedUp()
        open(p)
        reach(By.textContains("✓ P-1.0.apk"), "P-1.0.apk", "resultado")
        assertFalse(device.hasObject(By.textContains("Salve uma cópia da chave")))
    }

    @Test
    fun restoringAnotherKeyAsksFirst() {
        val p = project("P", "main.ss" to main)
        GameBuilder(context, store).build(p, BuildTarget.APK)
        val copy = File(context.cacheDir, "chave.p12")
        copy.outputStream().use { keys.export("senha-boa-1".toCharArray(), it) }
        val original = keys.fingerprint()
        assertTrue(keys.file.delete())
        GameBuilder(context, store).build(p, BuildTarget.APK, newKey = true)
        val other = keys.fingerprint()

        fun restore(password: String) {
            onScreen { keyCopies().restoreFrom(Uri.fromFile(copy)) }
            find(By.text("Digite a senha escolhida quando a cópia foi feita."), "pergunta da senha")
            device.findObjects(By.clazz(EditText::class.java).pkg(pkg)).last().text = password
            find(By.text("OK"), "OK").click()
        }
        open(p)
        restore("senha-errada")
        find(By.textContains("A senha está errada"), "senha errada")
        assertEquals(other, keys.fingerprint())
        device.pressBack()
        if (device.hasObject(By.text("OK"))) device.pressBack()
        restore("senha-boa-1")
        find(action("Trocar a chave"), "pergunta antes de trocar")
        shot("74-trocar-chave")
        assertEquals(other, keys.fingerprint())
        find(action("Trocar a chave"), "trocar").click()
        waitFor("chave trocada") { keys.fingerprint() == original }
        copy.delete()
    }

    /** The project came from another phone, and the key did not. */
    @Test
    fun aMissingKeyIsAskedFor() {
        val p = project("P", "main.ss" to main)
        p.saveGameInfo(p.gameInfo().copy(packageName = "io.github.mindstone.game.p", versionCode = 3))
        open(p)
        build("chave que não está neste celular")
        shot("76-falta-a-chave")
        onScreen {
            fun texts(v: View): List<TextView> =
                if (v is ViewGroup) (0 until v.childCount).flatMap { texts(v.getChildAt(it)) } else listOfNotNull(v as? TextView)
            fun card(v: View): MaterialCardView? =
                v as? MaterialCardView ?: (v as? ViewGroup)?.let { g -> (0 until g.childCount).firstNotNullOfOrNull { card(g.getChildAt(it)) } }
            val box = card(window.decorView)!!
            for (t in texts(box)) {
                val contrast = ColorUtils.calculateContrast(t.currentTextColor, box.cardBackgroundColor.defaultColor)
                assertTrue("\"${t.text}\" is hard to read: $contrast", contrast >= 4.5)
            }
        }
        assertFalse(keys.exists)
        reach(action("Restaurar cópia"), "Restaurar", "restaurar")
        press("Criar outra chave")
        reach(By.textContains("✓ P-1.0.apk"), "P-1.0.apk", "gerado com outra chave")
        assertEquals(4, p.gameInfo().versionCode)
    }

    /** Android closed the app while the user chose to write over the older copy. */
    @Test
    fun aLostCopyDoesNotDeleteTheOlderOne() {
        val p = project("P", "main.ss" to main)
        GameBuilder(context, store).build(p, BuildTarget.APK)
        val old = p.file("copia-antiga.p12").apply { writeText("a cópia boa") }
        open(p)
        onScreen { keyCopies().write(null, GameInstaller.uri(context, old)) }
        device.waitForIdle()
        android.os.SystemClock.sleep(1_000)
        assertEquals("a cópia boa", old.readText())
        assertFalse(keys.backedUp)
    }

    @Test
    fun whatChangedElsewhereIsNotUndone() {
        val p = project("P", "main.ss" to main)
        open(p)
        find(field("1.0"), "versão")
        device.pressHome()
        waitFor("fora da tela") { frontActivity() !is BuildActivity }
        p.saveGameInfo(p.gameInfo().copy(name = "Outro", version = "1.1"))
        // Back to the same screen, as from the list of recent apps.
        context.startActivity(context.packageManager.getLaunchIntentForPackage(pkg)!!.setClass(context, BuildActivity::class.java)
            .putExtra("project", "P").addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP))
        find(field("1.1"), "versão nova")
        device.pressBack()
        // Before Android 11 the keyboard may be open, and the first one closes it.
        if (!device.wait(Until.gone(By.text("Gerar jogo: P")), 2_000)) device.pressBack()
        waitFor("saiu") { frontActivity() !is BuildActivity }
        assertEquals("1.1", p.gameInfo().version)
        assertEquals("Outro", p.gameInfo().name)
    }

    @Test
    fun samePackageInTwoProjectsWarns() {
        val p = project("P", "main.ss" to main)
        GameBuilder(context, store).build(p, BuildTarget.APK)
        val q = project("Q", "main.ss" to main)
        q.saveGameInfo(q.gameInfo().copy(packageName = p.gameInfo().packageName, versionCode = 1))
        open(q)
        reach(By.textContains("O projeto P tem o mesmo identificador"), "mesmo identificador", "aviso")
        press("Separar")
        waitFor("sem aviso") { !device.hasObject(By.textContains("mesmo identificador")) }
        assertNull(q.gameInfo().packageName)
        assertNull("the old one would replace P's game", GameBuilder(context, store).last(q, BuildTarget.APK))
        assertNotNull(p.gameInfo().packageName)
    }

    @Test
    fun rotatingDuringTheBuildKeepsIt() {
        val p = project("P", "main.ss" to main)
        open(p)
        press("Gerar")
        device.setOrientationLeft()
        waitFor("tela deitada") { device.displayWidth > device.displayHeight }
        waitFor("fim do build") { !Builds.running }
        reach(By.textContains("✓ P-1.0.apk"), "P-1.0.apk", "resultado deitado")
        shot("75-gerado-deitado")
        assertEquals(1, p.gameInfo().versionCode)
    }

    @Test
    fun invalidVersionIsExplained() {
        val p = project("P", "main.ss" to main)
        open(p)
        type(1, "1.0 beta")
        press("Gerar")
        find(By.textContains("Na versão, use letras"), "explicação")
        assertFalse(Builds.running)
        assertEquals("1.0", p.gameInfo().version)
    }

    /** The installer and the share sheet are Android's; what they get must be right. */
    @Test
    fun otherAppsCanReadTheGame() {
        val p = project("P", "main.ss" to main)
        val file = (GameBuilder(context, store).build(p, BuildTarget.APK) as BuildOutcome.Done).file
        val uri = GameInstaller.uri(context, file)
        assertEquals("application/vnd.android.package-archive", GameInstaller.mime(file))
        assertEquals(file.length(), context.contentResolver.openInputStream(uri)!!.use { it.readBytes() }.size.toLong())
        val installer = Intent(Intent.ACTION_VIEW).setDataAndType(uri, GameInstaller.mime(file))
        assertNotNull("no installer", installer.resolveActivity(context.packageManager))
        assertNull("nothing installed is in the way", GameInstaller.conflict(context, file))
        // The app itself stands in for a game signed with another key.
        assertTrue(GameInstaller.installedCode(context, context.packageName) > 0)
    }
}
