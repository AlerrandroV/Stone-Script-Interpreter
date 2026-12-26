package io.github.alerrandrov.mindstone

import android.content.Context
import android.content.SharedPreferences

/** What the project screen remembers of each project: open files and open folders. */
object ScreenMemory {
    fun tabs(context: Context): SharedPreferences = context.getSharedPreferences("tabs", Context.MODE_PRIVATE)
    fun folders(context: Context): SharedPreferences = context.getSharedPreferences("folders", Context.MODE_PRIVATE)

    fun renamed(context: Context, from: String, to: String) {
        if (from == to) return
        tabs(context).let { it.edit().putString(to, it.getString(from, null)).remove(from).apply() }
        folders(context).let { it.edit().putStringSet(to, it.getStringSet(from, null)).remove(from).apply() }
    }

    fun deleted(context: Context, name: String) {
        tabs(context).edit().remove(name).apply()
        folders(context).edit().remove(name).apply()
    }
}
