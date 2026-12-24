package io.github.alerrandrov.mindstone

import android.app.Activity
import android.content.Context
import android.net.Uri
import android.widget.EditText
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.runner.lifecycle.ActivityLifecycleMonitorRegistry
import androidx.test.runner.lifecycle.Stage
import androidx.test.uiautomator.By
import androidx.test.uiautomator.Until
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File
import java.util.regex.Pattern

/** The first screen: the projects. */
@RunWith(AndroidJUnit4::class)
class ProjectListTest : UiTest() {
    private fun openList() {
        launch(MainActivity::class.java)
        find(By.text("Projetos"), "lista de projetos")
    }

    private fun withoutExamples() {
        context.getSharedPreferences("mindstone", Context.MODE_PRIVATE).edit().putBoolean("examples_installed_v1", true).commit()
    }

    private fun hold(name: String, action: String) {
        find(By.text(name), "projeto $name").longClick()
        find(By.text(action), "opção $action").click()
    }

    private fun answerName(name: String) {
        fill(By.clazz(EditText::class.java).focused(true), "campo de nome", name)
        find(By.res("android:id/button1"), "botão OK").click()
    }

    private fun listScreen(): MainActivity {
        var found: Activity? = null
        waitFor("lista em primeiro plano") {
            instrumentation.runOnMainSync {
                found = ActivityLifecycleMonitorRegistry.getInstance().getActivitiesInStage(Stage.RESUMED).firstOrNull()
            }
            found is MainActivity
        }
        return found as MainActivity
    }

    private fun import(file: File) = listScreen().let { screen ->
        instrumentation.runOnMainSync { screen.importFrom(Uri.fromFile(file)) }
    }

    @Test
    fun freshInstallShowsTheExamples() {
        openList()
        for (name in listOf("Cripta", "Hello", "Snake")) find(By.text(name), "exemplo $name")
        shot("50-projetos")
        assertEquals("main.ss", store.get("Snake")!!.main())
    }

    @Test
    fun newProjectOpensWithoutErrors() {
        openList()
        find(By.text("Novo projeto"), "botão Novo projeto").click()
        answerName("Meu jogo 2")
        find(By.textStartsWith("✓"), "editor sem erros")
        assertTrue(editor().text.contains("Olá, mundo"))
        assertTrue(store.get("Meu jogo 2")!!.file("main.ss").isFile)
        shot("51-projeto-novo")
    }

    /** What versions before projects left: loose scripts, a package and a save. */
    @Test
    fun oldScriptsAppearInMeusScripts() {
        val old = File(context.filesDir, "scripts").apply { mkdirs() }
        File(old, "jogo.ss").writeText(
            "var c = import caixa\nstorage.Set(\"lido\", storage.Get(\"recorde\", 0) + c.Um())\n>`1,1,oi\n"
        )
        File(old, "packages/caixa").mkdirs()
        File(old, "packages/caixa/main.ss").writeText("func Um()\n  return 1\n")
        val name = File(old, "jogo.ss").path.replace(Regex("[^A-Za-z0-9.-]"), "_") + ".txt"
        File(context.filesDir, "storage").apply { mkdirs() }.resolve(name).writeText("int\trecorde\t41\n")
        withoutExamples()
        openList()
        find(By.text("Meus scripts"), "projeto com os scripts antigos")
        assertFalse(device.hasObject(By.text("Hello")))
        hold("Meus scripts", "Rodar")
        val save = File(context.filesDir, "saves/Meus scripts/jogo.ss.txt")
        waitFor("o jogo leu o valor antigo") { save.isFile && save.readText().contains("lido\t42") }
    }

    @Test
    fun renameDuplicateAndDelete() {
        withoutExamples()
        val p = project("Um", "nota.txt" to "x")
        p.saves.mkdirs()
        File(p.saves, "main.ss.txt").writeText("int\tn\t1\n")
        openList()
        hold("Um", "Renomear")
        answerName("Dois")
        find(By.text("Dois"), "nome novo na lista")
        assertTrue(File(context.filesDir, "saves/Dois/main.ss.txt").isFile)
        hold("Dois", "Duplicar")
        find(By.text("Dois 2"), "cópia na lista")
        assertEquals("x", store.get("Dois 2")!!.read("nota.txt"))
        hold("Dois", "Apagar")
        find(By.textContains("dados salvos"), "aviso dos dados salvos")
        find(By.res("android:id/button1"), "Apagar").click()
        // The question hides the list, so a missing name alone does not mean deleted.
        waitFor("dados apagados") { !File(context.filesDir, "saves/Dois").exists() }
        find(By.text("Dois 2"), "a cópia continua")
        assertTrue(device.wait(Until.gone(By.text("Dois")), TIMEOUT))
    }

    @Test
    fun emptyListExplains() {
        withoutExamples()
        openList()
        find(By.textContains("Nenhum projeto"), "explicação")
        find(By.text("Importar"), "botão Importar")
        find(By.text("Novo projeto"), "botão Novo projeto")
        shot("52-lista-vazia")
    }

    @Test
    fun importsALooseScript() {
        withoutExamples()
        openList()
        val file = File(context.cacheDir, "meu_teste.txt").apply { writeText(">`1,1,oi\n") }
        import(file)
        find(By.text("meu_teste"), "projeto aberto com o nome do script")
        find(By.text("main.ss"), "script como principal")
        assertEquals(">`1,1,oi\n", store.get("meu_teste")!!.read("main.ss"))
        file.delete()
    }

    @Test
    fun importsAProjectZip() {
        withoutExamples()
        val p = project("Ação 2", "main.ss" to ">`1,1,oi\n", "sons/a.ss" to "x")
        val zip = File(context.cacheDir, "qualquer.zip").apply { outputStream().use { ProjectZip.export(p, it) } }
        openList()
        find(By.text("Ação 2"), "projeto original")
        import(zip)
        find(By.text("Ação 2 2"), "projeto importado")
        assertEquals("x", store.get("Ação 2 2")!!.read("sons/a.ss"))
        zip.delete()
    }

    @Test
    fun aBadZipIsExplained() {
        withoutExamples()
        openList()
        val file = File(context.cacheDir, "ruim.zip").apply { writeText("isto não é um zip") }
        import(file)
        assertTrue(device.wait(Until.gone(By.textContains("Aguarde")), TIMEOUT))
        find(By.textContains("Nenhum projeto"), "lista continua vazia")
        assertEquals(emptyList<Project>(), store.list())
        file.delete()
    }

    /** Android reads zips with its own code: see ProjectZipTest for the same on a PC. */
    @Test
    fun importsAZipWithWindowsAccents() {
        withoutExamples()
        openList()
        val file = File(context.cacheDir, "windows.zip")
        java.util.zip.ZipOutputStream(file.outputStream(), java.nio.charset.Charset.forName("IBM850")).use { z ->
            z.putNextEntry(java.util.zip.ZipEntry("Ação 2/main.ss"))
            z.write(">`1,1,oi\n".toByteArray())
            z.closeEntry()
        }
        import(file)
        find(By.text("Ação 2"), "projeto com acento no nome")
        assertEquals(">`1,1,oi\n", store.get("Ação 2")!!.read("main.ss"))
        file.delete()
    }

    /** The terminal and the console must not stay in the folder that had this name before. */
    @Test
    fun aReusedNameIsAnotherProjectInTheTools() {
        withoutExamples()
        project("Cripta", "velho.txt" to "x")
        launch(ToolsActivity::class.java, "project" to "Cripta")
        find(By.textContains("console StoneScript"), "console")
        find(By.clazz(EditText::class.java), "linha de comando").text = "var segredo = 5150"
        device.pressEnter()
        find(By.text(Pattern.compile("terminal", Pattern.CASE_INSENSITIVE)), "aba Terminal").click()
        find(By.textContains("/Cripta $"), "terminal no projeto")
        openList()
        hold("Cripta", "Renomear")
        answerName("Cripta antiga")
        find(By.text("Cripta antiga"), "nome novo na lista")
        val new = project("Cripta")
        launch(ToolsActivity::class.java, "project" to "Cripta")
        find(By.clazz(EditText::class.java), "linha de comando").text = "\"valor \" + segredo"
        device.pressEnter()
        find(By.textContains("valor segredo"), "console novo, sem a variável")
        find(By.text(Pattern.compile("terminal", Pattern.CASE_INSENSITIVE)), "aba Terminal").click()
        find(By.textContains("/Cripta $"), "terminal no projeto novo")
        find(By.clazz(EditText::class.java), "linha de comando").text = "echo oi > feito.txt"
        device.pressEnter()
        waitFor("o arquivo foi para o projeto novo") { new.file("feito.txt").isFile }
        assertFalse(store.get("Cripta antiga")!!.file("feito.txt").exists())
    }
}
