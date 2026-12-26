package io.github.alerrandrov.mindstone

import android.content.ClipboardManager
import android.content.Context
import android.view.View
import android.widget.CheckBox
import android.widget.EditText
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.uiautomator.By
import androidx.test.uiautomator.Until
import java.util.regex.Pattern
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith

/** The screens about GitHub, with a made-up site. */
@RunWith(AndroidJUnit4::class)
class GitHubScreenTest : UiTest() {
    private val site = FakeGitHub()
    private lateinit var github: GitHub
    private val remotes get() = Remotes(store, github)

    @Before
    fun connect() {
        GitAuthor("Ana", "ana@example.com").save(context.filesDir)
        github = site.open(context.filesDir, ReversedSealer)
        GitHub.instead = github
    }

    /** What a test leaves going on would keep the projects from the next one. */
    @After
    fun stopWork() {
        site.holding = false
        instrumentation.runOnMainSync { VersionWork.cancel() }
        workEnds()
    }

    private fun signIn() = assertTrue(github.waitFor(github.startLogin()) { false })

    private fun Versions.saveAll(message: String) = save(changes().map { it.path }, message)
    private fun titles(p: Project) = Versions(store, p).history().map { it.title }

    private fun started(vararg files: Pair<String, String>): Versions =
        Versions(store, project("P", *files)).apply { start(); saveAll("Primeira") }

    /** The person is in, with a project that came from ana/jogo. */
    private fun downloaded(vararg texts: Pair<String, String>): Project {
        signIn()
        site.repos["ana/jogo"] = FakeGitHub.Repo(true).apply { commit("Primeira", *texts) }
        return remotes.download("ana/jogo", GitProgress())
    }

    private val there get() = site.repos.getValue("ana/jogo")

    private fun open(p: Project) {
        launch(VersionsActivity::class.java, "project" to p.name)
        waitFor("tela Versões") { frontActivity() is VersionsActivity }
    }

    private fun workEnds() = waitFor("fim do trabalho") { !VersionWork.running }

    private fun click(id: Int) {
        val screen = frontActivity()
        instrumentation.runOnMainSync { screen?.findViewById<View>(id)?.performClick() }
    }

    @Test
    fun signsInAndPublishes() {
        site.accepted = false
        val v = started("main.ss" to "um")
        open(v.project)
        press("Publicar no GitHub")
        find(By.text("WDJB-MJHT"), "código")
        shot("90-github-codigo")
        tap(action("Copiar código"), "copiar")
        instrumentation.runOnMainSync {
            val clip = (context.getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager).primaryClip
            assertEquals("WDJB-MJHT", clip?.getItemAt(0)?.text?.toString())
        }
        site.accepted = true
        val private = find(By.clazz(CheckBox::class.java).text("Privado"), "privado")
        assertTrue("it was going to be public", private.isChecked)
        shot("91-github-publicar")
        fill(By.res(pkg, "repo_name"), "nome do repositório", "meu jogo")
        tap(action("Publicar"), "publicar")
        find(By.textContains("letras sem acento"), "nome recusado")
        fill(By.res(pkg, "repo_name"), "nome do repositório", "meu-jogo")
        tap(By.clazz(CheckBox::class.java).textContains("anônimo"), "e-mail anônimo")
        tap(action("Publicar"), "publicar")
        find(By.text("GitHub: ana/meu-jogo"), "ligado")
        find(By.textContains("já está no GitHub"), "em dia")
        shot("92-github-ligado")
        assertTrue(site.repos.getValue("ana/meu-jogo").private)
        assertEquals(v.history().first().id, site.repos.getValue("ana/meu-jogo").main)
        assertEquals("42+ana@users.noreply.github.com", GitAuthor.load(context.filesDir)?.email)
    }

    @Test
    fun cancellingTheCodeSignsNobodyIn() {
        site.accepted = false
        open(started("main.ss" to "um").project)
        press("Publicar no GitHub")
        find(By.text("WDJB-MJHT"), "código")
        tap(By.text(Pattern.compile("cancelar|cancel", Pattern.CASE_INSENSITIVE)), "cancelar")
        assertTrue(device.wait(Until.gone(By.text("WDJB-MJHT")), TIMEOUT))
        assertNull(github.user)
        assertEquals(0, site.repos.size)
    }

    @Test
    fun signsOut() {
        val p = downloaded("main.ss" to "um")
        open(p)
        find(By.text("GitHub: ana/jogo"), "ligado")
        menu("Conta no GitHub: ana")
        find(By.textContains("Authorized OAuth Apps"), "onde cancelar no site")
        shot("93-github-sair")
        tap(action("Sair do GitHub"), "sair")
        waitFor("fora da conta") { github.user == null }
        menu("Entrar no GitHub")
        waitFor("dentro da conta") { github.user != null }
    }

    /** Opening the screen looks at GitHub by itself. */
    @Test
    fun countsSendsAndReceives() {
        val p = downloaded("main.ss" to "um", "outro.ss" to "a")
        there.commit("Do PC", "main.ss" to "um", "outro.ss" to "b")
        p.write("main.ss", "dois")
        Versions(store, p).saveAll("Do celular")
        open(p)
        find(By.text("1 versão para enviar · 1 para receber"), "contadores")
        shot("94-github-contadores")
        press("Enviar")
        find(By.textContains("Receba"), "pede para receber antes")
        tap(By.res("android:id/button1"), "ok")
        press("Receber")
        find(By.text("2 versões para enviar"), "depois de juntar")
        assertEquals("dois", p.read("main.ss"))
        assertEquals("b", p.read("outro.ss"))
        press("Enviar")
        find(By.textContains("já está no GitHub"), "em dia")
        assertEquals(Versions(store, p).history().first().id, there.main)
    }

    @Test
    fun withoutInternetTheScreenStillOpens() {
        val p = downloaded("main.ss" to "um")
        site.offline()
        open(p)
        find(By.text("GitHub: ana/jogo"), "ligado")
        press("Receber")
        find(By.textContains("Sem internet"), "aviso")
        tap(By.res("android:id/button1"), "ok")
        assertEquals(listOf("Primeira"), titles(p))
    }

    @Test
    fun aMissingRepositoryLeavesTheProjectAlone() {
        val p = downloaded("main.ss" to "um")
        site.repos.clear()
        open(p)
        press("Receber")
        find(By.textContains("não encontrou o repositório"), "aviso")
        tap(By.res("android:id/button1"), "ok")
        menu("Desligar do GitHub")
        tap(action("Desligar"), "desligar")
        find(action("Publicar no GitHub"), "só no celular")
        assertEquals("um", p.read("main.ss"))
        assertEquals(listOf("Primeira"), titles(p))
    }

    @Test
    fun cancelLeavesEverythingAsItWas() {
        val p = downloaded("main.ss" to "um")
        p.write("main.ss", "dois")
        Versions(store, p).saveAll("Do celular")
        val before = there.main
        site.holding = true
        open(p)
        press("Enviar")
        find(By.textStartsWith("Enviando"), "andamento")
        shot("95-github-enviando")
        press("Cancelar")
        workEnds()
        find(By.text("1 versão para enviar"), "ainda por enviar")
        assertEquals(before, there.main)
        site.holding = false
        press("Enviar")
        find(By.textContains("já está no GitHub"), "em dia")
    }

    @Test
    fun rotationWhileSendingSendsOnce() {
        val p = downloaded("main.ss" to "um")
        p.write("main.ss", "dois")
        Versions(store, p).saveAll("Do celular")
        site.holding = true
        open(p)
        find(action("Enviar"), "enviar")
        click(R.id.github_send)
        click(R.id.github_send)
        device.setOrientationLeft()
        device.waitForIdle()
        click(R.id.github_send)
        assertTrue(VersionWork.running)
        site.holding = false
        workEnds()
        assertEquals(1, site.asked.count { it.startsWith("POST") && it.endsWith("/git-receive-pack") })
        assertEquals(Versions(store, p).history().first().id, there.main)
    }

    /** The list waits for the work; what it is, and how to stop it, does not. */
    @Test
    fun comingBackWhileSendingStillOffersToCancel() {
        val p = downloaded("main.ss" to "um")
        p.write("main.ss", "dois")
        Versions(store, p).saveAll("Do celular")
        site.holding = true
        open(p)
        press("Enviar")
        find(By.textStartsWith("Enviando"), "andamento")
        open(p)
        find(By.textStartsWith("Enviando"), "andamento, de volta")
        press("Cancelar")
        workEnds()
        find(By.text("1 versão para enviar"), "ainda por enviar")
    }

    @Test
    fun conflictsNeedEveryChoice() {
        val p = downloaded("a.ss" to "um\n", "b.ss" to "um\n", "main.ss" to "")
        there.commit("Do PC", "a.ss" to "do pc\n", "b.ss" to "do pc\n", "main.ss" to "")
        p.write("a.ss", "daqui\n")
        p.write("b.ss", "daqui\n")
        Versions(store, p).saveAll("Daqui")
        open(p)
        press("Receber")
        find(By.text("a.ss"), "primeiro arquivo")
        waitFor("tela das escolhas") { frontActivity() is ConflictsActivity }
        shot("96-github-escolhas")
        assertFalse(find(action("Concluir"), "concluir").isEnabled)
        tap(By.desc("a.ss: do GitHub"), "a.ss do GitHub")
        assertFalse(find(action("Concluir"), "concluir").isEnabled)
        tap(By.text("a.ss"), "diferença")
        find(By.text("− daqui"), "linha daqui")
        find(By.text("+ do pc"), "linha de lá")
        shot("97-github-diferenca")
        device.pressBack()
        device.setOrientationLeft()
        device.waitForIdle()
        device.setOrientationNatural()
        tap(By.desc("b.ss: deste celular"), "b.ss daqui")
        waitFor("tudo escolhido") { steady { find(action("Concluir"), "concluir").isEnabled } }
        press("Concluir")
        waitFor("volta a Versões") { frontActivity() is VersionsActivity }
        assertEquals("do pc\n", p.read("a.ss"))
        assertEquals("daqui\n", p.read("b.ss"))
        assertEquals("Junta com o GitHub", titles(p).first())
    }

    @Test
    fun leavingTheChoicesChangesNothing() {
        val p = downloaded("main.ss" to "um\n")
        there.commit("Do PC", "main.ss" to "do pc\n")
        p.write("main.ss", "daqui\n")
        Versions(store, p).saveAll("Daqui")
        open(p)
        press("Receber")
        find(By.desc("main.ss: do GitHub"), "escolha")
        device.pressBack()
        // Android 16 may spend the first one on the keyboard of the test before, already gone.
        if (!device.wait(Until.gone(By.desc("main.ss: do GitHub")), 2_000)) device.pressBack()
        find(By.text("1 versão para enviar · 1 para receber"), "como antes")
        assertEquals("daqui\n", p.read("main.ss"))
    }

    @Test
    fun receivingWithTheEditorOpen() {
        val p = downloaded("main.ss" to "um", "outro.ss" to "a")
        there.commit("Do PC", "main.ss" to "um", "outro.ss" to "veio do pc")
        openProject(p)
        tap(By.desc("Arquivos"), "gaveta")
        tap(By.desc("Arquivo outro.ss"), "outro arquivo")
        assertEditorHas("a")
        tap(By.desc("Arquivos"), "gaveta")
        tap(By.desc("Arquivo principal main.ss"), "principal")
        write("digitado agora")
        menu("Versões")
        press("Receber")
        find(By.textContains("para enviar"), "recebido")
        device.pressBack()
        assertEditorHas("digitado agora")
        assertTrue("Antes de receber" in titles(p))
        tap(By.text("outro.ss"), "aba")
        assertEditorHas("veio do pc")
    }

    @Test
    fun withoutAClientIdTheScreenExplains() {
        GitHub.instead = GitHub(context.filesDir, "", ReversedSealer, site::connect, System::currentTimeMillis, {})
        open(started("main.ss" to "um").project)
        press("Publicar no GitHub")
        find(By.textContains("compilado sem"), "explicação")
        assertEquals(emptyList<String>(), site.asked)
    }

    @Test
    fun downloadsFromTheList() {
        site.repos["ana/jogo"] = FakeGitHub.Repo(true).apply { commit("Primeira", "main.ss" to ">do github") }
        site.repos["ana/outro"] = FakeGitHub.Repo(false).apply { commit("Primeira", "main.ss" to "") }
        launch(MainActivity::class.java)
        menu("Baixar do GitHub")
        press("Entrar no GitHub")
        find(By.text("ana/jogo"), "lista")
        find(By.text("ana/outro"), "lista")
        shot("98-github-baixar")
        fill(By.clazz(EditText::class.java), "busca", "jog")
        assertTrue(device.wait(Until.gone(By.text("ana/outro")), TIMEOUT))
        tap(By.text("ana/jogo"), "repositório")
        assertEditorHas(">do github")
        assertEquals(listOf("Primeira"), titles(store.get("jogo")!!))
    }

    @Test
    fun downloadsAPublicLinkWithoutSigningIn() {
        site.repos["bia/aberto"] = FakeGitHub.Repo(false).apply { commit("Primeira", "main.ss" to ">aberto") }
        launch(CloneActivity::class.java)
        fill(By.clazz(EditText::class.java), "link", "https://github.com/bia/aberto")
        press("Baixar")
        assertEditorHas(">aberto")
        launch(CloneActivity::class.java)
        fill(By.clazz(EditText::class.java), "link", "https://github.com/bia/nada")
        press("Baixar")
        find(By.textContains("não encontrado"), "aviso")
    }

    @Test
    fun theTerminalSendsReceivesAndDownloads() {
        val p = downloaded("main.ss" to "um\n")
        fun type(line: String) {
            fill(By.clazz(EditText::class.java), "linha de comando", line)
            device.pressEnter()
        }
        launch(ToolsActivity::class.java, "project" to p.name)
        tap(action("Terminal"), "aba Terminal")
        there.commit("Do PC", "main.ss" to "do pc\n")
        type("git pull")
        find(By.textContains("recebido"), "git pull")
        assertEquals("do pc\n", p.read("main.ss"))
        p.write("main.ss", "daqui\n")
        Versions(store, p).saveAll("Daqui")
        type("git push")
        find(By.textContains("1 versão enviada"), "git push")
        there.commit("Do PC", "main.ss" to "um\n")
        p.write("main.ss", "outra\n")
        Versions(store, p).saveAll("Outra")
        type("git pull")
        find(By.textContains("abra Versões"), "pede as escolhas")
        assertEquals("outra\n", p.read("main.ss"))
        type("git clone https://github.com/ana/jogo")
        find(By.textContains("jogo 2"), "git clone")
        assertEquals("um\n", store.get("jogo 2")!!.read("main.ss"))
        shot("99-github-terminal")
    }
}
