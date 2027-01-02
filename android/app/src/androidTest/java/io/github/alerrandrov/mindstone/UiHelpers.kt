package io.github.alerrandrov.mindstone

import android.app.Activity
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
import androidx.test.runner.lifecycle.ActivityLifecycleMonitorRegistry
import androidx.test.runner.lifecycle.Stage
import androidx.test.uiautomator.By
import androidx.test.uiautomator.BySelector
import androidx.test.uiautomator.StaleObjectException
import androidx.test.uiautomator.UiDevice
import androidx.test.uiautomator.UiObject2
import androidx.test.uiautomator.UiScrollable
import androidx.test.uiautomator.UiSelector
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

/**
 * What the screen tests share: they drive the real app on an emulator.
 * Every step saves a screenshot to
 * files/screenshots, which android/tools/collect-screenshots.sh brings.
 */
abstract class UiTest {
    protected val instrumentation = InstrumentationRegistry.getInstrumentation()
    protected val context: Context = instrumentation.targetContext
    protected val device: UiDevice = UiDevice.getInstance(instrumentation)
    protected val pkg: String = context.packageName
    protected val shots = File(context.filesDir, "screenshots").apply { mkdirs() }
    protected val prefix = "api${Build.VERSION.SDK_INT}"

    /**
     * Screens left by the test before could still be starting (a change of
     * theme makes them again) and use the data that is being cleared.
     */
    private fun closeScreens() {
        instrumentation.runOnMainSync {
            val monitor = ActivityLifecycleMonitorRegistry.getInstance()
            for (stage in Stage.values().filter { it != Stage.DESTROYED }) {
                monitor.getActivitiesInStage(stage).toList().forEach { it.finish() }
            }
        }
        instrumentation.waitForIdleSync()
    }

    @Before
    fun resetAppData() {
        closeScreens()
        for (dir in listOf("scripts", "projects", "saves", "storage", "packages", "builds", "keys", "github", "tmp-clone")) File(context.filesDir, dir).deleteRecursively()
        File(context.filesDir, "git-autor").delete()
        instrumentation.runOnMainSync(LinuxTerminal::reset)
        // The terminal that most tests use is the simple one: its text can be found on the screen.
        Linux.of(context).apply { remove(); on = false }
        for (name in listOf("tabs", "folders")) context.getSharedPreferences(name, Context.MODE_PRIVATE).edit().clear().commit()
        ProjectStore.reset()
        GitHub.instead = null
        instrumentation.runOnMainSync {
            ConsoleSession.reset()
            ShellSession.reset()
        }
        context.getSharedPreferences("mindstone", Context.MODE_PRIVATE).edit().clear().commit()
        device.setOrientationNatural()
        // Android shows "Viewing full screen" the first time an app hides
        // the system bars, dimming everything behind it. Users dismiss it
        // once; mark it as seen so it does not cover the game.
        device.executeShellCommand("settings put secure immersive_mode_confirmations confirmed")
        dismissSystemDialogs()
    }

    @After
    fun restoreRotation() {
        // Upright first: Android keeps the last frozen rotation, and applied it again during the next test.
        device.setOrientationNatural()
        device.unfreezeRotation()
    }

    // ------------------------------------------------------------- helpers

    protected fun launch(activity: Class<*>, vararg extras: Pair<String, String>) {
        val intent = Intent(context, activity)
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TASK)
        for ((key, value) in extras) intent.putExtra(key, value)
        context.startActivity(intent)
        if (device.wait(Until.hasObject(By.pkg(pkg).depth(0)), TIMEOUT)) return
        // Something else may be covering the app: try once more without it.
        dismissSystemDialogs()
        assertTrue("the app did not come to the front", device.wait(Until.hasObject(By.pkg(pkg).depth(0)), TIMEOUT))
    }

    /**
     * Closes system dialogs left by other apps. On the emulators, a crash in
     * a preinstalled app (Messages, on API 24) leaves "... has stopped" over
     * everything until someone answers it.
     */
    protected fun dismissSystemDialogs() {
        device.executeShellCommand("am broadcast -a android.intent.action.CLOSE_SYSTEM_DIALOGS")
        repeat(3) {
            val dialog = device.findObject(By.pkg("android").textContains("has stopped"))
                ?: device.findObject(By.pkg("android").textContains("keeps stopping"))
                ?: device.findObject(By.pkg("android").textContains("isn't responding"))
                ?: return
            val button = device.findObject(By.res("android:id/aerr_close"))
                ?: device.findObject(By.res("android:id/button1"))
                ?: device.findObject(By.res("android:id/aerr_wait"))
            if (button != null) button.click() else device.pressBack()
            device.wait(Until.gone(By.text(dialog.text)), 2_000)
        }
    }

    protected fun find(selector: BySelector, what: String): UiObject2 =
        device.wait(Until.findObject(selector), TIMEOUT) ?: run {
            shot("FALHA-$what")
            fail("not found on screen: $what")
            throw AssertionError()
        }

    /** Finds something and uses it; the screen may be drawn again between the two. */
    protected fun <T> steady(step: () -> T): T {
        val end = SystemClock.uptimeMillis() + TIMEOUT
        while (true) {
            try {
                return step()
            } catch (e: StaleObjectException) {
                if (SystemClock.uptimeMillis() > end) throw e
                SystemClock.sleep(100)
            }
        }
    }

    protected fun tap(selector: BySelector, what: String) = steady { find(selector, what).click() }

    protected fun hold(selector: BySelector, what: String) = steady { find(selector, what).longClick() }

    protected fun fill(selector: BySelector, what: String, text: String) = steady { find(selector, what).text = text }

    /** Types a name in the dialog in front. One still opening refuses the text in silence: it is typed again. */
    protected fun typeName(name: String) {
        val field = By.clazz(EditText::class.java).focused(true)
        waitFor("nome $name no campo") {
            fill(field, "campo de nome", name)
            device.wait(Until.hasObject(By.copy(field).textStartsWith(name)), 1_000)
        }
    }

    /** Replaces the visible editor's text. */
    protected fun write(text: String) = fill(By.clazz(EditText::class.java), "editor", text)

    protected fun assertEditorHas(text: String) = waitFor("editor com $text") {
        try {
            device.findObject(By.clazz(EditText::class.java))?.text?.contains(text) == true
        } catch (e: StaleObjectException) {
            false  // drawn again meanwhile
        }
    }

    /** Finds it further down too. */
    protected fun reach(selector: BySelector, text: String, what: String): UiObject2 {
        if (!device.wait(Until.hasObject(selector), 3_000)) {
            UiScrollable(UiSelector().scrollable(true)).scrollIntoView(UiSelector().textContains(text))
        }
        return find(selector, what)
    }

    protected fun press(label: String) = steady { reach(action(label), label, "botão $label").click() }

    /** The screen in front. */
    protected fun frontActivity(): Activity? {
        var found: Activity? = null
        instrumentation.runOnMainSync {
            found = ActivityLifecycleMonitorRegistry.getInstance().getActivitiesInStage(Stage.RESUMED).firstOrNull()
        }
        return found
    }

    protected fun shot(name: String) {
        device.waitForIdle()
        device.takeScreenshot(File(shots, "$prefix-$name.png"))
    }

    protected val store get() = ProjectStore(context.filesDir)

    /** A project with these files; main.ss is empty unless given. */
    protected fun project(name: String, vararg files: Pair<String, String>): Project {
        val p = store.create(name, "")
        for ((rel, text) in files) p.file(rel).apply { parentFile!!.mkdirs() }.writeText(text)
        return p
    }

    /** A script of the project "Teste". */
    protected fun scriptFile(name: String): File =
        (store.get("Teste") ?: store.create("Teste", "")).file("$name.ss")

    protected fun writeScript(name: String, text: String) = scriptFile(name).writeText(text)

    protected fun openProject(p: Project) = launch(ProjectActivity::class.java, "project" to p.name)

    /** Runs a script as the game of its own project. */
    protected fun play(script: String) = play(project("Jogo", "main.ss" to script).file("main.ss"))

    protected fun play(file: File) = launch(GameActivity::class.java, "path" to file.path)

    /** The visible editor's text; an EditText hides nothing from UiAutomator. */
    protected fun editor() = find(By.clazz(EditText::class.java), "editor")

    protected fun example(name: String) = project(
        name, "main.ss" to context.assets.open("examples/$name.ss").use { it.readBytes().decodeToString() },
    ).file("main.ss")

    protected fun openMenu() = tap(By.desc(Pattern.compile("Mais opções|More options")), "menu")

    protected fun menu(label: String) {
        openMenu()
        tap(By.text(label), "item $label")
    }

    protected fun waitFor(what: String, condition: () -> Boolean) {
        val end = SystemClock.uptimeMillis() + TIMEOUT
        while (!condition()) {
            if (SystemClock.uptimeMillis() > end) {
                shot("FALHA-$what")
                fail("timed out waiting for: $what")
            }
            SystemClock.sleep(200)
        }
    }

    protected fun appIsRunning() = device.hasObject(By.pkg(pkg))

    /** Toolbar actions are shown in capitals by the theme ("NOVO"). */
    protected fun action(label: String): BySelector =
        By.text(Pattern.compile(Pattern.quote(label), Pattern.CASE_INSENSITIVE))

    /**
     * Asserts that at least [min] screen pixels match [test], which proves
     * the game really drew. On failure the analyzed image is saved too.
     */
    protected fun assertPixels(what: String, min: Int, test: (r: Int, g: Int, b: Int) -> Boolean) {
        val bitmap: Bitmap = instrumentation.uiAutomation.takeScreenshot()
            ?: run { fail("$what: the screenshot failed"); return }
        var matching = 0
        var lit = 0
        for (y in 0 until bitmap.height step 2) {
            for (x in 0 until bitmap.width step 2) {
                val c = bitmap.getPixel(x, y)
                val r = Color.red(c)
                val g = Color.green(c)
                val b = Color.blue(c)
                if (test(r, g, b)) matching++
                if (r + g + b > 60) lit++
            }
        }
        if (matching < min) {
            File(shots, "$prefix-FALHA-pixels-$what.png").outputStream().use {
                bitmap.compress(Bitmap.CompressFormat.PNG, 100, it)
            }
            fail("$what: $matching matching pixels (need $min); $lit non-black of ${bitmap.width / 2 * (bitmap.height / 2)} sampled; image ${bitmap.width}x${bitmap.height}")
        }
    }

    protected val yellow = { r: Int, g: Int, b: Int -> r > 200 && g > 200 && b < 90 }

    protected fun inject(event: InputEvent) {
        assertTrue("could not inject $event", instrumentation.uiAutomation.injectInputEvent(event, true))
    }

    /** A gamepad button, as a DualShock 4 sends it. */
    protected fun gamepadButton(keyCode: Int) {
        val now = SystemClock.uptimeMillis()
        for (action in listOf(KeyEvent.ACTION_DOWN, KeyEvent.ACTION_UP)) {
            inject(KeyEvent(now, now, action, keyCode, 0, 0, KeyCharacterMap.VIRTUAL_KEYBOARD, 0, 0, InputDevice.SOURCE_GAMEPAD))
        }
    }

    /** Moves a gamepad's sticks/axes (joystick motion event). */
    protected fun gamepadAxes(vararg axes: Pair<Int, Float>) {
        val now = SystemClock.uptimeMillis()
        val props = arrayOf(MotionEvent.PointerProperties().apply { id = 0; toolType = MotionEvent.TOOL_TYPE_UNKNOWN })
        val coords = arrayOf(MotionEvent.PointerCoords().apply { for ((a, v) in axes) setAxisValue(a, v) })
        val event = MotionEvent.obtain(now, now, MotionEvent.ACTION_MOVE, 1, props, coords, 0, 0, 1f, 1f,
            KeyCharacterMap.VIRTUAL_KEYBOARD, 0, InputDevice.SOURCE_JOYSTICK, 0)
        inject(event)
        event.recycle()
    }

    protected fun assertGameCloses(why: String) =
        assertTrue(why, device.wait(Until.gone(By.pkg(pkg)), TIMEOUT))

    companion object {
        const val TIMEOUT = 10_000L
    }
}
