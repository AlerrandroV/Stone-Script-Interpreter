package io.github.alerrandrov.mindstone

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

/** How much sound is written ahead, in frames at 48000 Hz. */
class SoundQueueTest {
    /** Breaks until an output that needs [need] frames ahead plays without stopping. */
    private fun breaks(queue: SoundQueue, need: Int): Int {
        var n = 0
        while (queue.size < need && n < 100) {
            queue.broke()
            n++
        }
        return n
    }

    @Test
    fun startsShort() {
        assertEquals("20 ms at least", 960, SoundQueue(turn = 192, rate = 48000, room = 20000).size)
        assertEquals("two turns of a slower device", 2176, SoundQueue(turn = 1088, rate = 48000, room = 20000).size)
        assertEquals("never over the room", 800, SoundQueue(turn = 1088, rate = 48000, room = 800).size)
    }

    /** Wireless headphones take 40 ms at a time, whatever Android says of the speaker. */
    @Test
    fun headphonesGetEnoughAfterFewBreaksAndNotMuchMore() {
        val queue = SoundQueue(turn = 192, rate = 48000, room = 20000)
        val need = 2 * 48000 * 40 / 1000
        val n = breaks(queue, need)
        assertTrue("the sound broke $n times", n <= 4)
        assertTrue("${queue.size} frames", queue.size <= need * 3 / 2)
    }

    @Test
    fun growsNoLargerThanTheRoom() {
        val queue = SoundQueue(turn = 192, rate = 48000, room = 3000)
        repeat(50) { queue.broke() }
        assertEquals(3000, queue.size)
    }

    /**
     * [seconds] of sound on an output that needs [need] frames ahead, with a
     * hiccup of the phone every [hiccup] seconds: how many times it broke.
     */
    private fun play(queue: SoundQueue, seconds: Int, need: Int, hiccup: Int = 0): Int {
        var n = 0
        for (piece in 1..seconds * 100) {
            if (queue.size < need || (hiccup > 0 && piece % (hiccup * 100) == 0)) {
                queue.broke()
                n++
            } else {
                queue.played(480)
            }
        }
        return n
    }

    /** The delay used to grow at each hiccup and stay: 20 ms became 340 after seven. */
    @Test
    fun hiccupsDoNotAddUp() {
        val queue = SoundQueue(turn = 192, rate = 48000, room = 20000)
        play(queue, seconds = 600, need = 0, hiccup = 30)
        play(queue, seconds = 20, need = 0)
        assertEquals(960, queue.size)
    }

    @Test
    fun theBreaksOfHeadphonesThatConnectAreSoonForgotten() {
        val queue = SoundQueue(turn = 192, rate = 48000, room = 20000)
        repeat(7) { queue.broke() }
        play(queue, seconds = 15, need = 0)
        assertEquals(960, queue.size)
    }

    /** Trying a shorter queue breaks the sound when the output does need it: seldom, then. */
    @Test
    fun anOutputThatNeedsMoreIsNotTriedOverAndOver() {
        val queue = SoundQueue(turn = 192, rate = 48000, room = 20000)
        val n = play(queue, seconds = 600, need = 3840)
        assertTrue("the sound broke $n times in 10 minutes", n <= 7)
        assertTrue("${queue.size} frames", queue.size in 3840..3840 * 3 / 2)
    }

    @Test
    fun theConsoleTellsTheDelay() {
        assertEquals("", soundReport(rate = 0, ahead = 0, total = 0, breaks = 0, fast = false))
        assertEquals(
            "som: 45 ms na fila, 180 ms até ouvir, 3 falha(s), 48000 Hz, modo rápido",
            soundReport(rate = 48000, ahead = 45, total = 180, breaks = 3, fast = true),
        )
        assertEquals(
            "som: 20 ms na fila, 0 falha(s), 44100 Hz, modo comum",
            soundReport(rate = 44100, ahead = 20, total = 0, breaks = 0, fast = false),
        )
    }
}
