package io.github.alerrandrov.mindstone

import android.os.Build
import android.widget.EditText
import androidx.appcompat.app.AppCompatDelegate
import androidx.core.view.WindowCompat
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.runner.lifecycle.ActivityLifecycleMonitorRegistry
import androidx.test.runner.lifecycle.Stage
import androidx.test.uiautomator.By
import androidx.test.uiautomator.UiObject2
import com.google.android.material.color.MaterialColors
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Test
import org.junit.runner.RunWith

/** Every screen of the IDE in light and dark: screenshots, and buttons that can be found and touched. */
@RunWith(AndroidJUnit4::class)
class LookTest : UiTest() {
    private fun night(on: Boolean?) = instrumentation.runOnMainSync {
        AppCompatDelegate.setDefaultNightMode(
            when (on) {
                null -> AppCompatDelegate.MODE_NIGHT_FOLLOW_SYSTEM
                true -> AppCompatDelegate.MODE_NIGHT_YES
                false -> AppCompatDelegate.MODE_NIGHT_NO
            }
        )
    }

    @After
    fun followTheSystem() = night(null)

    private fun hasText(o: UiObject2): Boolean = !o.text.isNullOrEmpty() || o.children.any { hasText(it) }

    /** What is wrong with the visible buttons that show no text. */
    private fun badButtons(screen: String): List<String> {
        val min = 48 * context.resources.displayMetrics.density - 1
        val lists = device.findObjects(By.pkg(pkg).scrollable(true)).map { it.visibleBounds }
        // A row that a list shows only the edge of: its text is further down.
        fun cut(o: UiObject2) = o.visibleBounds.let { b -> b.height() < min && lists.any { b.bottom == it.bottom || b.top == it.top } }
        return device.findObjects(By.pkg(pkg).clickable(true))
            .filter { it.className != EditText::class.java.name && !hasText(it) && !cut(it) }
            .mapNotNull { o ->
                val size = o.visibleBounds
                when {
                    o.contentDescription.isNullOrEmpty() -> "$screen: ${o.className} at $size has no description"
                    size.width() < min || size.height() < min -> "$screen: ${o.contentDescription} is only $size"
                    else -> null
                }
            }
    }

    private fun visitAll(theme: String): List<String> {
        val bad = mutableListOf<String>()
        fun look(screen: String) {
            bad += badButtons("$theme/$screen")
            shot("60-$theme-$screen")
        }
        launch(MainActivity::class.java)
        find(By.text("Cripta"), "lista")
        look("lista")
        launch(ProjectActivity::class.java, "project" to "Visual", "file" to "mapa.lua")
        find(By.text("mapa.lua"), "aba")
        look("projeto-lua")
        find(By.text("main.ss"), "aba do principal").click()
        find(By.textStartsWith("✓"), "projeto")
        look("projeto")
        find(By.desc("Arquivos"), "botão da gaveta").click()
        find(By.desc("Novo arquivo"), "gaveta")
        look("gaveta")
        launch(BuildActivity::class.java, "project" to "Visual")
        find(By.text("Escolher imagem"), "tela de gerar")
        look("gerar")
        launch(VersionsActivity::class.java, "project" to "Visual")
        find(By.text("Primeira versão"), "histórico")
        look("versoes")
        find(By.text("mapa.lua"), "arquivo que mudou").click()
        find(By.text("+ -- fim"), "linha nova")
        look("mudanca")
        device.setOrientationLeft()
        waitFor("tela deitada") { device.displayWidth > device.displayHeight }
        look("mudanca-deitado")
        device.pressBack()
        find(By.text("mapa.lua"), "versões deitada")
        look("versoes-deitado")
        device.setOrientationNatural()
        waitFor("tela em pé") { device.displayWidth < device.displayHeight }
        find(By.text("Primeira versão"), "histórico de novo").click()
        find(action("Voltar para esta versão"), "versão")
        look("versao")
        launch(ToolsActivity::class.java, "project" to "Visual")
        find(By.textContains("console StoneScript"), "console")
        for (line in listOf("1 + 2", "NaoExiste()")) {
            find(By.clazz(EditText::class.java), "linha de comando").text = line
            device.pressEnter()
        }
        find(By.textContains("unknown function"), "erro no console")
        look("console")
        find(action("Terminal"), "aba Terminal").click()
        find(By.textContains("/Visual $"), "terminal")
        find(By.clazz(EditText::class.java), "linha de comando").text = "mindstone check main.ss"
        device.pressEnter()
        find(By.textContains("main.ss: sem erros"), "resposta do terminal")
        look("terminal")
        return bad
    }

    private fun prepare() {
        project("Visual", "main.ss" to context.assets.open("examples/cripta.ss").use { it.readBytes().decodeToString() },
            "mapa.lua" to Templates.lua("mapa.lua"), "sons/Passos.ss" to "", "packages/caixa/main.ss" to "").let { p ->
            GitAuthor("Ana", "ana@example.com").save(context.filesDir)
            Versions(store, p).run {
                start()
                save(changes().map { it.path }, "Primeira versão")
            }
            p.file("mapa.lua").writeText(p.read("mapa.lua").lines().drop(1).joinToString("\n") + "\n-- fim\n")
        }
    }

    @Test
    fun iconButtonsAreLabelledAndLargeEnoughInLight() {
        prepare()
        night(false)
        assertEquals(emptyList<String>(), visitAll("claro"))
    }

    @Test
    fun iconButtonsAreLabelledAndLargeEnoughInDark() {
        prepare()
        night(true)
        assertEquals(emptyList<String>(), visitAll("escuro"))
    }

    /** Dark icons on light bars, light ones on dark bars. */
    @Test
    fun theClockIsReadableInLightAndDark() {
        for (dark in listOf(false, true)) {
            night(dark)
            launch(MainActivity::class.java)
            waitFor("lista") { frontActivity() is MainActivity }
            instrumentation.runOnMainSync {
                val window = ActivityLifecycleMonitorRegistry.getInstance().getActivitiesInStage(Stage.RESUMED).first().window
                val bars = WindowCompat.getInsetsController(window, window.decorView)
                assertEquals("status bar icons, dark=$dark", !dark, bars.isAppearanceLightStatusBars)
                if (Build.VERSION.SDK_INT < 35) {
                    @Suppress("DEPRECATION")
                    assertEquals("status bar, dark=$dark", !dark, MaterialColors.isColorLight(window.statusBarColor))
                }
            }
        }
    }

    /** Text already in the terminal must follow the theme. */
    @Test
    fun changingTheThemeKeepsTheScreen() {
        prepare()
        night(false)
        launch(ToolsActivity::class.java, "project" to "Visual")
        find(By.clazz(EditText::class.java), "linha de comando").text = "NaoExiste()"
        device.pressEnter()
        find(By.textContains("unknown function"), "erro no console")
        night(true)
        find(By.textContains("unknown function"), "o texto continua")
        shot("61-console-trocou-para-escuro")
    }
}
