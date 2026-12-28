package io.github.alerrandrov.mindstone

import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import kotlin.math.abs
import kotlin.math.max

/**
 * Turns Android keyboard and gamepad events into the script's inputs
 * (SPEC 15.6): `keyboard`, `gamepad`, and the game's ten `key` actions.
 *
 * Tested with a DualShock 4: on Android its D-pad arrives as the HAT axes
 * and L2/R2 as trigger axes, so both come through [onMotion] as well.
 *
 * One event may be several calls to the engine (a key and its text, a button
 * and its action). The frames run through [step], so that none of them falls
 * between two of those calls and sees half an event.
 */
class GameInput(private val engine: () -> Long) {
    // Gamepad slots: the device id in each slot, or -1.
    private val padIds = IntArray(MAX_PADS) { -1 }
    private val keysDown = HashSet<String>()
    private val padButtonsDown = Array(MAX_PADS) { HashSet<String>() }

    // A `key` action is held while any source holds it (a key, a button,
    // the D-pad, the stick), so count the holders.
    private val actionHolders = IntArray(10)
    private val hatActions = HashSet<Int>()
    private val stickActions = HashSet<Int>()

    fun isGamepad(event: KeyEvent) = isGamepadSource(event.source)

    /** Runs a frame of the game; from any thread. */
    @Synchronized
    fun step() = NativeEngine.step(engine())

    /** Registers a gamepad that is already connected or was just plugged in. */
    @Synchronized
    fun deviceAdded(device: InputDevice?) {
        if (device == null || device.isVirtual || !isGamepadSource(device.sources)) return
        slotFor(device.id, device.name)
    }

    @Synchronized
    fun deviceRemoved(deviceId: Int) {
        val index = padIds.indexOf(deviceId)
        if (index < 0) return
        releasePad(index)
        padIds[index] = -1
        NativeEngine.padConnected(engine(), index, false, "")
    }

    /** Returns true if the event was used. */
    @Synchronized
    fun onKey(event: KeyEvent, down: Boolean): Boolean {
        val handle = engine()
        if (handle == 0L) return false
        if (isGamepad(event)) {
            val index = slotFor(event.deviceId, event.device?.name) ?: return false
            val button = buttonName(event.keyCode) ?: return false
            val held = padButtonsDown[index]
            if (button in DIRECTIONS) {
                if (down) keyDpad[index].add(button) else keyDpad[index].remove(button)
            }
            if (down && held.add(button)) {
                NativeEngine.padButton(handle, index, button, true)
                buttonAction(button)?.let { holdAction(it, true) }
            } else if (!down && held.remove(button)) {
                NativeEngine.padButton(handle, index, button, false)
                buttonAction(button)?.let { holdAction(it, false) }
            }
            return true
        }
        val key = keyName(event.keyCode)
        if (down) {
            if (keysDown.add(key)) {
                NativeEngine.keyEvent(handle, key, true)
                keyAction(event.keyCode)?.let { holdAction(it, true) }
            }
            // Typed text repeats with the key, like in a text field.
            val c = event.unicodeChar
            if (c != 0 && !Character.isISOControl(c)) NativeEngine.textEvent(handle, String(Character.toChars(c)))
        } else if (keysDown.remove(key)) {
            NativeEngine.keyEvent(handle, key, false)
            keyAction(event.keyCode)?.let { holdAction(it, false) }
        }
        return true
    }

    /** Sticks, triggers and the HAT D-pad. Returns true if the event was used. */
    @Synchronized
    fun onMotion(event: MotionEvent): Boolean {
        if (!isGamepadSource(event.source) || event.actionMasked != MotionEvent.ACTION_MOVE) return false
        val handle = engine()
        if (handle == 0L) return false
        val index = slotFor(event.deviceId, event.device?.name) ?: return false
        val device = event.device

        fun axis(a: Int): Float {
            val v = event.getAxisValue(a)
            val flat = max(device?.getMotionRange(a, event.source)?.flat ?: 0f, STICK_DEADZONE)
            return if (abs(v) < flat) 0f else v
        }
        val lx = axis(MotionEvent.AXIS_X)
        val ly = axis(MotionEvent.AXIS_Y)
        NativeEngine.padAxis(handle, index, NativeEngine.AXIS_LX, lx)
        NativeEngine.padAxis(handle, index, NativeEngine.AXIS_LY, ly)
        NativeEngine.padAxis(handle, index, NativeEngine.AXIS_RX, axis(MotionEvent.AXIS_Z))
        NativeEngine.padAxis(handle, index, NativeEngine.AXIS_RY, axis(MotionEvent.AXIS_RZ))
        NativeEngine.padAxis(
            handle, index, NativeEngine.AXIS_L2,
            max(event.getAxisValue(MotionEvent.AXIS_LTRIGGER), event.getAxisValue(MotionEvent.AXIS_BRAKE)),
        )
        NativeEngine.padAxis(
            handle, index, NativeEngine.AXIS_R2,
            max(event.getAxisValue(MotionEvent.AXIS_RTRIGGER), event.getAxisValue(MotionEvent.AXIS_GAS)),
        )

        // The HAT D-pad becomes the up/down/left/right buttons.
        val hatX = event.getAxisValue(MotionEvent.AXIS_HAT_X)
        val hatY = event.getAxisValue(MotionEvent.AXIS_HAT_Y)
        val hat = HashSet<String>()
        if (hatX < -0.5f) hat.add("left")
        if (hatX > 0.5f) hat.add("right")
        if (hatY < -0.5f) hat.add("up")
        if (hatY > 0.5f) hat.add("down")
        // Some controllers send the D-pad as keys instead; a button held
        // that way is not released by the HAT reading zero.
        val held = padButtonsDown[index]
        val fromHat = hatDpad[index]
        for (dir in DIRECTIONS) {
            if (dir in hat) {
                if (fromHat.add(dir) && held.add(dir)) NativeEngine.padButton(handle, index, dir, true)
            } else if (fromHat.remove(dir) && dir !in keyDpad[index] && held.remove(dir)) {
                NativeEngine.padButton(handle, index, dir, false)
            }
        }
        setActions(hatActions, hat.mapNotNull { buttonAction(it) }.toSet())

        // The left stick also drives the directional `key` actions, with
        // some hysteresis so it does not flicker around the threshold.
        val stick = HashSet<Int>()
        fun dir(value: Float, negative: Int, positive: Int) {
            when {
                value <= -STICK_PRESS || (value <= -STICK_RELEASE && negative in stickActions) -> stick.add(negative)
                value >= STICK_PRESS || (value >= STICK_RELEASE && positive in stickActions) -> stick.add(positive)
            }
        }
        dir(lx, NativeEngine.LEFT, NativeEngine.RIGHT)
        dir(ly, NativeEngine.UP, NativeEngine.DOWN)
        setActions(stickActions, stick)
        return true
    }

    /** Lets go of everything, e.g. when the game loses focus. */
    @Synchronized
    fun releaseAll() {
        val handle = engine()
        if (handle == 0L) return
        for (key in keysDown) NativeEngine.keyEvent(handle, key, false)
        keysDown.clear()
        for (i in 0 until MAX_PADS) releasePad(i)
        for (a in actionHolders.indices) {
            if (actionHolders[a] > 0) NativeEngine.release(handle, a)
            actionHolders[a] = 0
        }
        hatActions.clear()
        stickActions.clear()
    }

    // ------------------------------------------------------------ helpers

    // D-pad directions held through key events and through the HAT axes.
    private val keyDpad = Array(MAX_PADS) { HashSet<String>() }
    private val hatDpad = Array(MAX_PADS) { HashSet<String>() }

    private fun releasePad(index: Int) {
        val handle = engine()
        for (button in padButtonsDown[index]) {
            if (handle != 0L) NativeEngine.padButton(handle, index, button, false)
        }
        padButtonsDown[index].clear()
        keyDpad[index].clear()
        hatDpad[index].clear()
    }

    private fun slotFor(deviceId: Int, name: String?): Int? {
        val existing = padIds.indexOf(deviceId)
        if (existing >= 0) return existing
        val free = padIds.indexOf(-1)
        if (free < 0) return null
        padIds[free] = deviceId
        val handle = engine()
        if (handle != 0L) NativeEngine.padConnected(handle, free, true, name ?: "gamepad")
        return free
    }

    private fun setActions(current: HashSet<Int>, wanted: Set<Int>) {
        for (a in current.toList()) if (a !in wanted) {
            current.remove(a)
            holdAction(a, false)
        }
        for (a in wanted) if (current.add(a)) holdAction(a, true)
    }

    private fun holdAction(action: Int, down: Boolean) {
        val handle = engine()
        if (handle == 0L) return
        if (down) {
            if (actionHolders[action]++ == 0) NativeEngine.press(handle, action)
        } else if (actionHolders[action] > 0) {
            if (--actionHolders[action] == 0) NativeEngine.release(handle, action)
        }
    }

    companion object {
        const val MAX_PADS = 4
        private const val STICK_DEADZONE = 0.1f
        private const val STICK_PRESS = 0.5f
        private const val STICK_RELEASE = 0.35f
        private val DIRECTIONS = listOf("up", "down", "left", "right")

        fun isGamepadSource(source: Int) =
            (source and InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD ||
                (source and InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK

        /** Keyboard key names for the `keyboard` namespace (SPEC 15.6). */
        fun keyName(code: Int): String = when (code) {
            in KeyEvent.KEYCODE_A..KeyEvent.KEYCODE_Z -> ('a' + (code - KeyEvent.KEYCODE_A)).toString()
            in KeyEvent.KEYCODE_0..KeyEvent.KEYCODE_9 -> ('0' + (code - KeyEvent.KEYCODE_0)).toString()
            in KeyEvent.KEYCODE_F1..KeyEvent.KEYCODE_F12 -> "f${code - KeyEvent.KEYCODE_F1 + 1}"
            in KeyEvent.KEYCODE_NUMPAD_0..KeyEvent.KEYCODE_NUMPAD_9 -> "numpad${code - KeyEvent.KEYCODE_NUMPAD_0}"
            KeyEvent.KEYCODE_SPACE -> "space"
            KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_NUMPAD_ENTER -> "enter"
            KeyEvent.KEYCODE_TAB -> "tab"
            KeyEvent.KEYCODE_DEL -> "backspace"
            KeyEvent.KEYCODE_FORWARD_DEL -> "delete"
            KeyEvent.KEYCODE_ESCAPE -> "escape"
            KeyEvent.KEYCODE_DPAD_UP -> "up"
            KeyEvent.KEYCODE_DPAD_DOWN -> "down"
            KeyEvent.KEYCODE_DPAD_LEFT -> "left"
            KeyEvent.KEYCODE_DPAD_RIGHT -> "right"
            KeyEvent.KEYCODE_SHIFT_LEFT, KeyEvent.KEYCODE_SHIFT_RIGHT -> "shift"
            KeyEvent.KEYCODE_CTRL_LEFT, KeyEvent.KEYCODE_CTRL_RIGHT -> "ctrl"
            KeyEvent.KEYCODE_ALT_LEFT, KeyEvent.KEYCODE_ALT_RIGHT -> "alt"
            KeyEvent.KEYCODE_MOVE_HOME -> "home"
            KeyEvent.KEYCODE_MOVE_END -> "end"
            KeyEvent.KEYCODE_PAGE_UP -> "pageup"
            KeyEvent.KEYCODE_PAGE_DOWN -> "pagedown"
            KeyEvent.KEYCODE_INSERT -> "insert"
            KeyEvent.KEYCODE_MINUS -> "minus"
            KeyEvent.KEYCODE_EQUALS -> "equals"
            KeyEvent.KEYCODE_COMMA -> "comma"
            KeyEvent.KEYCODE_PERIOD -> "period"
            KeyEvent.KEYCODE_SLASH -> "slash"
            KeyEvent.KEYCODE_SEMICOLON -> "semicolon"
            KeyEvent.KEYCODE_APOSTROPHE -> "apostrophe"
            KeyEvent.KEYCODE_GRAVE -> "grave"
            KeyEvent.KEYCODE_LEFT_BRACKET -> "leftbracket"
            KeyEvent.KEYCODE_RIGHT_BRACKET -> "rightbracket"
            KeyEvent.KEYCODE_BACKSLASH -> "backslash"
            else -> KeyEvent.keyCodeToString(code).removePrefix("KEYCODE_").lowercase()
        }

        /** Gamepad button names: the generic A/B/X/Y layout (SPEC 15.6). */
        fun buttonName(code: Int): String? = when (code) {
            KeyEvent.KEYCODE_BUTTON_A -> "a"
            KeyEvent.KEYCODE_BUTTON_B -> "b"
            KeyEvent.KEYCODE_BUTTON_X -> "x"
            KeyEvent.KEYCODE_BUTTON_Y -> "y"
            KeyEvent.KEYCODE_BUTTON_L1 -> "l1"
            KeyEvent.KEYCODE_BUTTON_R1 -> "r1"
            KeyEvent.KEYCODE_BUTTON_L2 -> "l2"
            KeyEvent.KEYCODE_BUTTON_R2 -> "r2"
            KeyEvent.KEYCODE_BUTTON_THUMBL -> "l3"
            KeyEvent.KEYCODE_BUTTON_THUMBR -> "r3"
            KeyEvent.KEYCODE_BUTTON_START -> "start"
            KeyEvent.KEYCODE_BUTTON_SELECT -> "select"
            KeyEvent.KEYCODE_BUTTON_MODE -> "home"
            KeyEvent.KEYCODE_DPAD_UP -> "up"
            KeyEvent.KEYCODE_DPAD_DOWN -> "down"
            KeyEvent.KEYCODE_DPAD_LEFT -> "left"
            KeyEvent.KEYCODE_DPAD_RIGHT -> "right"
            KeyEvent.KEYCODE_DPAD_CENTER -> "a"
            else -> null
        }

        /** The game's `key` actions on the gamepad (SPEC 15.3). */
        fun buttonAction(button: String): Int? = when (button) {
            "left" -> NativeEngine.LEFT
            "right" -> NativeEngine.RIGHT
            "up" -> NativeEngine.UP
            "down" -> NativeEngine.DOWN
            "a" -> NativeEngine.PRIMARY
            "b" -> NativeEngine.BACK
            "x" -> NativeEngine.ABILITY1
            "y" -> NativeEngine.ABILITY2
            "l1" -> NativeEngine.BUMP_L
            "r1" -> NativeEngine.BUMP_R
            else -> null
        }

        /** The game's `key` actions on the keyboard (same keys as the terminal). */
        fun keyAction(code: Int): Int? = when (code) {
            KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_A -> NativeEngine.LEFT
            KeyEvent.KEYCODE_DPAD_RIGHT, KeyEvent.KEYCODE_D -> NativeEngine.RIGHT
            KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_W -> NativeEngine.UP
            KeyEvent.KEYCODE_DPAD_DOWN, KeyEvent.KEYCODE_S -> NativeEngine.DOWN
            KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_NUMPAD_ENTER, KeyEvent.KEYCODE_SPACE -> NativeEngine.PRIMARY
            KeyEvent.KEYCODE_X -> NativeEngine.BACK
            KeyEvent.KEYCODE_Q -> NativeEngine.ABILITY1
            KeyEvent.KEYCODE_E -> NativeEngine.ABILITY2
            KeyEvent.KEYCODE_Z -> NativeEngine.BUMP_L
            KeyEvent.KEYCODE_C -> NativeEngine.BUMP_R
            else -> null
        }
    }
}
