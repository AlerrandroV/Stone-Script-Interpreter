package io.github.alerrandrov.mindstone

/** Runs the game that `mindstone build` put in assets/game.msb. */
class GameActivity : GameScreen() {
    override fun open(storage: String): Long =
        NativeEngine.createBundle(assets.open("game.msb").use { it.readBytes() }, storage)
}
