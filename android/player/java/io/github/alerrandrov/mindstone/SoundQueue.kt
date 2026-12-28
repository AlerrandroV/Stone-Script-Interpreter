package io.github.alerrandrov.mindstone

/**
 * How many frames of sound to keep written ahead: a new sound waits for all of
 * them. [turn] is what the device takes at a time and [room] the most there is.
 *
 * It grows when the sound breaks and goes back after a while without breaks,
 * or each hiccup of the phone would delay every sound until the game closes.
 * Headphones that connect break it several times in a row, so that is soon.
 */
class SoundQueue(private val turn: Int, rate: Int, private val room: Int) {
    var size = minOf(maxOf(2 * turn, rate / 50), room)
        private set

    private val smaller = ArrayList<Int>()  // the sizes it had, to go back to
    private val soon = 2L * rate
    private var patience = soon  // frames without a break before going back
    private var calm = 0L
    private var trying = false  // just went back: does the device cope?

    /** The sound broke: this output, headphones perhaps, needs more ahead. */
    fun broke() {
        if (trying && calm < soon) patience = minOf(patience * 8, 512 * soon)  // it does not: seldom try again
        trying = false
        calm = 0
        if (size == room) return
        smaller.add(size)
        size = minOf(maxOf(size + turn, size + size / 2), room)
    }

    /** [frames] more were written with no break. */
    fun played(frames: Int) {
        calm += frames
        if (calm < patience || smaller.isEmpty()) return
        size = smaller.removeAt(smaller.size - 1)
        calm = 0
        trying = true
    }
}
