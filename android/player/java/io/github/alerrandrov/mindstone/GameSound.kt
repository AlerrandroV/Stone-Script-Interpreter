package io.github.alerrandrov.mindstone

import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioTrack

/**
 * Plays what the game's scripts play (SPEC 14.3). Its thread pulls the mixed
 * sound from the engine, so the engine must outlive it: see [close].
 */
class GameSound(private val handle: Long) {
    private var thread: Thread? = null
    private var paused = false
    @Volatile private var running = false
    @Volatile private var failed = false

    /** The longest that a sound had to wait for the ones before it, in ms, once the output got going. */
    @Volatile var delay = 0
        private set

    /** Called from the game thread after each step: opens the output once something plays. */
    @Synchronized
    fun update() {
        if (thread?.isAlive == true || paused || failed || !NativeEngine.audioUsed(handle)) return
        NativeEngine.setAudioOutput(handle, NativeEngine.AUDIO_ON)
        running = true
        thread = Thread({ run() }, THREAD).apply { start() }
    }

    /** Stops the sound where it is; false if the thread did not finish in time. */
    @Synchronized
    fun pause(): Boolean {
        paused = true
        running = false
        val t = thread ?: return true
        t.join(1000)
        if (t.isAlive) return false
        thread = null
        return true
    }

    @Synchronized
    fun resume() {
        paused = false
    }

    /** False if the thread may still use the engine, which must then be left alone. */
    fun close(): Boolean = pause()

    private fun run() {
        android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_URGENT_AUDIO)
        while (running) {
            // Lost with the device it was playing on: opened again on the next turn.
            if (!playUntilStopped()) {
                failed = true
                NativeEngine.setAudioOutput(handle, NativeEngine.AUDIO_NONE)  // the game goes on, silent
                return
            }
        }
    }

    /** False if the output did not open or took no sound at all. */
    private fun playUntilStopped(): Boolean {
        val least = AudioTrack.getMinBufferSize(RATE, AudioFormat.CHANNEL_OUT_STEREO, AudioFormat.ENCODING_PCM_16BIT)
        if (least <= 0) return false
        val track = try {
            AudioTrack.Builder()
                .setAudioAttributes(
                    AudioAttributes.Builder()
                        .setUsage(AudioAttributes.USAGE_GAME)
                        .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                        .build(),
                )
                .setAudioFormat(
                    AudioFormat.Builder()
                        .setSampleRate(RATE)
                        .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                        .setChannelMask(AudioFormat.CHANNEL_OUT_STEREO)
                        .build(),
                )
                .setBufferSizeInBytes(2 * least)
                .build()
        } catch (e: RuntimeException) {  // no output, or too many open
            return false
        }
        var wrote = false
        try {
            track.play()
            val piece = ShortArray(2 * 512)
            var written = 0L
            while (running) {
                NativeEngine.mix(handle, piece)
                if (track.write(piece, 0, piece.size) <= 0) break
                wrote = true
                written += piece.size / 2
                if (written > RATE) delay = maxOf(delay, waiting(track, written))
            }
            track.pause()
            track.flush()
        } catch (e: IllegalStateException) {
            // Not initialized: the same as not opening.
        } finally {
            track.release()
        }
        return wrote || !running
    }

    /** What was written and not played yet, in ms. */
    private fun waiting(track: AudioTrack, written: Long): Int {
        val played = track.playbackHeadPosition.toLong() and 0xFFFFFFFFL  // an unsigned number that wraps
        return (((written - played) and 0xFFFFFFFFL) * 1000 / RATE).toInt()
    }

    companion object {
        const val THREAD = "mindstone-sound"
        private const val RATE = 44_100
    }
}
