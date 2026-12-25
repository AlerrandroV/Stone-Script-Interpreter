package io.github.alerrandrov.mindstone

import android.content.pm.PackageInfo
import android.content.pm.PackageManager
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import androidx.test.ext.junit.runners.AndroidJUnit4
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File
import kotlin.concurrent.thread

/** Makes games inside the app and asks Android what it sees in them. */
@RunWith(AndroidJUnit4::class)
class GameBuilderTest : UiTest() {
    private val builder get() = GameBuilder(context, store)
    private val main = ">`1,1,oi\n"

    private fun apk(p: Project): BuildOutcome.Done = when (val r = builder.build(p, BuildTarget.APK)) {
        is BuildOutcome.Done -> r
        BuildOutcome.MissingKey -> throw AssertionError("no key")
        is BuildOutcome.Failed -> throw AssertionError(r.message + r.problems.joinToString { "${it.file}:${it.line} ${it.message}" })
    }

    private fun info(file: File, flags: Int = 0): PackageInfo =
        context.packageManager.getPackageArchiveInfo(file.path, flags) ?: throw AssertionError("Android cannot read $file")

    @Suppress("DEPRECATION")
    private fun certificate(file: File) =
        info(file, PackageManager.GET_SIGNATURES).signatures!!.single().toByteArray()

    @Test
    fun buildsAnApkFromTheInstalledApp() {
        val p = project("Ação 2", "main.ss" to main)
        val r = apk(p)
        assertTrue(r.newKey)
        assertEquals(emptyList<BuildProblem>(), r.warnings)
        assertEquals("Acao_2-1.0.apk", r.file.name)
        assertEquals(r.file, builder.last(p, BuildTarget.APK))
        val seen = info(r.file, PackageManager.GET_PERMISSIONS)
        assertEquals("io.github.mindstone.game.acao_2", seen.packageName)
        assertEquals("1.0", seen.versionName)
        @Suppress("DEPRECATION")
        assertEquals(1, seen.versionCode)
        val permissions = seen.requestedPermissions.orEmpty().toList()
        assertEquals(permissions.toString(), 0, permissions.count { it.startsWith("android.permission.") })
        assertEquals(GameInfo("Ação 2", "1.0", 1, "io.github.mindstone.game.acao_2", null), p.gameInfo())
    }

    /** This one has a third engine, for emulators; the workflow measures a game made with the released app. */
    @Test
    fun aSmallGameHasNoLua() {
        val file = apk(project("P", "main.ss" to main)).file
        assertNull(GameEngineInfo.read(file)!!.luaAt)
        assertTrue("${file.length()} bytes", file.length() < 2_000_000)
    }

    @Test
    fun luaIsFoundInAModule() {
        val p = project("P", "main.ss" to "var u = import util\n", "util.ss" to "var m = Lua.Import(\"m\")\n", "m.lua" to "return {}\n")
        assertEquals("util.ss" to 1, GameEngineInfo.read(apk(p).file)!!.luaAt)
    }

    @Test
    fun processorsComeFromTheProject() {
        val p = project("P", "main.ss" to main, "project.cfg" to "processors = arm\n")
        val file = apk(p).file
        assertEquals(listOf("arm"), GameEngineInfo.read(file)!!.processors)
        // Said before Android refuses it, on a phone or an emulator that does not run it.
        val here = "armeabi-v7a" in android.os.Build.SUPPORTED_ABIS
        assertEquals(if (here) null else GameInstaller.Conflict.OTHER_PROCESSOR, GameInstaller.conflict(context, file))
        p.write("project.cfg", "processors = mips\n")
        val failed = builder.build(p, BuildTarget.APK) as BuildOutcome.Failed
        assertTrue(failed.message, failed.message.startsWith("project.cfg: processors: não conheço 'mips'"))
    }

    @Test
    fun codeGrowsAndTheKeyStays() {
        val p = project("P", "main.ss" to main)
        val first = apk(p)
        val certificate = certificate(first.file)
        p.saveGameInfo(p.gameInfo().copy(version = "1.1"))
        val renamed = store.rename(p, "Outro nome")
        val second = apk(renamed)
        assertFalse(second.newKey)
        assertEquals("io.github.mindstone.game.p", info(second.file).packageName)
        @Suppress("DEPRECATION")
        assertEquals(2, info(second.file).versionCode)
        assertArrayEquals(certificate, certificate(second.file))
        assertEquals("only the last one is kept", listOf(second.file.name), second.file.parentFile!!.list()!!.toList())
    }

    @Test
    fun aFailedBuildKeepsTheLastFileAndSaysWhere() {
        val p = project("P", "main.ss" to "var util = import sub/util\n", "sub/util.ss" to "var a = 1\n")
        val good = apk(p).file
        val bytes = good.readBytes()
        p.write("sub/util.ss", "var a = 1\n?a < 2 < 3\n  >oi\n")
        val r = builder.build(p, BuildTarget.APK) as BuildOutcome.Failed
        val problem = r.problems.single()
        assertEquals("sub/util.ss", problem.file)
        assertEquals(2, problem.line)
        assertFalse(problem.warning)
        assertArrayEquals(bytes, builder.last(p, BuildTarget.APK)!!.readBytes())
        assertEquals(1, p.gameInfo().versionCode)
    }

    @Test
    fun aMissingModuleIsAWarning() {
        val r = apk(project("P", "main.ss" to "?false\n  var x = import nada\n"))
        assertTrue(r.warnings.single().warning)
        assertEquals(2, r.warnings.single().line)
    }

    @Test
    fun globalPackagesAndTheMainFolderWork() {
        File(store.globalPackages, "caixa").mkdirs()
        File(store.globalPackages, "caixa/main.ss").writeText("func Um()\n  return 1\n")
        val p = project("P", "fases/um.ss" to "var c = import caixa\nvar u = import util\n", "util.ss" to "var a = 1\n")
        p.setMain("fases/um.ss")
        assertEquals(emptyList<BuildProblem>(), apk(p).warnings)
    }

    @Test
    fun theIconIsTheGames() {
        val p = project("P", "main.ss" to main)
        val red = Bitmap.createBitmap(432, 432, Bitmap.Config.ARGB_8888).apply { eraseColor(Color.RED) }
        p.file("icone.png").outputStream().use { red.compress(Bitmap.CompressFormat.PNG, 100, it) }
        p.saveGameInfo(p.gameInfo().copy(icon = "icone.png"))
        val file = apk(p).file
        val app = info(file).applicationInfo!!.apply {
            sourceDir = file.path
            publicSourceDir = file.path
        }
        val seen = Bitmap.createBitmap(108, 108, Bitmap.Config.ARGB_8888)
        app.loadIcon(context.packageManager).apply { setBounds(0, 0, 108, 108) }.draw(Canvas(seen))
        assertEquals(Integer.toHexString(Color.RED), Integer.toHexString(seen.getPixel(54, 54)))
        assertEquals(Integer.toHexString(Color.RED), Integer.toHexString(seen.getPixel(54, 12)))
    }

    /** The workflow plays this page in Chromium afterwards. */
    @Test
    fun buildsAWebPage() {
        val p = project("Pagina", "main.ss" to "var u = import lib/util\n>`1,1,@u.n@\nstorage.Set(\"rodou\", 1)\n", "lib/util.ss" to "var n = 7\n")
        p.saveGameInfo(p.gameInfo().copy(name = "Página & jogo"))
        val r = when (val made = builder.build(p, BuildTarget.WEB)) {
            is BuildOutcome.Done -> made
            BuildOutcome.MissingKey -> throw AssertionError("no key")
            is BuildOutcome.Failed -> throw AssertionError(made.message)
        }
        assertEquals("Pagina_jogo.html", r.file.name)
        assertFalse(r.newKey)
        assertFalse("a page is not signed", SigningKeys(context.filesDir).exists)
        assertEquals("only APKs count versions", 0, p.gameInfo().versionCode)
        val html = r.file.readText()
        assertTrue(html.contains("<title>Página &amp; jogo</title>"))
        assertFalse(html.contains("<script id=\"mindstone-game\" type=\"application/octet-stream\"></script>"))
        r.file.copyTo(File(shots, "$prefix-pagina.html"), overwrite = true)
        // One of each kind.
        apk(p)
        assertEquals(r.file, builder.last(p, BuildTarget.WEB))
    }

    /**
     * Two versions of a game, for android/tools/test-built-game.sh to
     * install one over the other: the second, made after renaming the
     * project and its main script, must be the same app and find what the first one stored.
     */
    @Test
    fun versionsForTheWorkflow() {
        val p = project("Jogo do celular", "main.ss" to "storage.Set(\"dado\", 41)\n")
        GitAuthor("Ana", "ana@example.com").save(context.filesDir)
        val versions = Versions(store, p).apply { start() }
        versions.save(listOf("main.ss"), "Primeira")
        apk(p).file.copyTo(File(shots, "gerado-1.apk"), overwrite = true)
        // Going back to before the first build does not make another game of it.
        versions.goBack(versions.history().single())
        // The workflow checks this history with git itself.
        p.dir.copyRecursively(File(shots, "projeto-com-git").apply { deleteRecursively() })
        val renamed = store.rename(p, "Outro nome")
        renamed.rename("main.ss", "aventura.ss")
        renamed.write("aventura.ss", "storage.Set(\"lido\", storage.Get(\"dado\", 0) + 1)\n")
        apk(renamed).file.copyTo(File(shots, "gerado-2.apk"), overwrite = true)
    }

    @Test
    fun webIsExplainedWithoutTheRuntime() {
        val name = GameBuilder.webRuntime
        try {
            GameBuilder.webRuntime = "nada.html"
            assertFalse(GameBuilder.canMakePages(context))
            assertTrue(builder.build(project("P", "main.ss" to main), BuildTarget.WEB) is BuildOutcome.Failed)
        } finally {
            GameBuilder.webRuntime = name
        }
        assertTrue(GameBuilder.canMakePages(context))
    }

    @Test
    fun aDeletedProjectsGameIsNotReplaced() {
        val p = project("P", "main.ss" to main)
        apk(p)
        store.delete(p)
        val again = project("P", "main.ss" to main)
        assertEquals("io.github.mindstone.game.p_2", info(apk(again).file).packageName)
    }

    /** Two at the same time, as from the screen and the terminal, must not mix. */
    @Test
    fun aSecondBuildWaits() {
        val p = project("P", "main.ss" to main)
        val results = java.util.Collections.synchronizedList(mutableListOf<BuildOutcome>())
        List(3) { thread { results.add(builder.build(p, BuildTarget.APK)) } }.forEach { it.join() }
        assertEquals(3, results.count { it is BuildOutcome.Done })
        assertEquals(1, results.count { it is BuildOutcome.Done && it.newKey })
        assertEquals(3, p.gameInfo().versionCode)
    }

    @Test
    fun aProjectWithoutAMainScriptIsExplained() {
        val p = project("P", "um.ss" to "", "dois.ss" to "")
        p.delete("main.ss")
        val r = builder.build(p, BuildTarget.APK) as BuildOutcome.Failed
        assertTrue(r.message, r.message.contains("principal"))
        assertNull(builder.last(p, BuildTarget.APK))
        assertNotNull(store.get("P"))
    }
}
