package io.github.alerrandrov.mindstone

import java.net.MalformedURLException
import java.net.URL
import java.text.Normalizer

/** Addresses at GitHub. The access to the account goes nowhere else, so everything that connects asks here. */
object GitHubUrl {
    private const val SITE = "github.com"
    private const val API = "api.github.com"
    private val LINK = Regex(
        "(?:(?:https://(?:[^/@\\s]*@)?)?(?:www\\.)?github\\.com/|git@github\\.com:|ssh://git@github\\.com/)(.+)",
        RegexOption.IGNORE_CASE,
    )
    private val REPO = Regex("[A-Za-z0-9][A-Za-z0-9-]*/[A-Za-z0-9._-]+")

    /** "ana/jogo", from a link to a repository or from that itself; null if it is something else. */
    fun parse(text: String): String? {
        val path = (LINK.matchEntire(text.trim())?.groupValues?.get(1) ?: text.trim()).removeSuffix("/").removeSuffix(".git")
        return path.takeIf { REPO.matches(it) && it.substringAfter('/') !in listOf(".", "..") }
    }

    private val NAME = Regex("[A-Za-z0-9._-]{1,100}")

    /** What GitHub takes as it is; it changes other names without saying. */
    fun isValidName(name: String) = NAME.matches(name) && name !in listOf(".", "..")

    fun of(repo: String) = "https://$SITE/$repo"

    private val SERVICE = Regex("(.+)(/info/refs\\?service=.*|/git-(?:upload|receive)-pack)")

    /**
     * What git asks of a repository, asked of the same one as [of] writes it:
     * a project from a PC may have a name in its address, or one for SSH.
     */
    fun plain(url: String): String {
        val (address, service) = SERVICE.matchEntire(url)?.destructured ?: return url
        return parse(address)?.let { of(it) + service } ?: url
    }

    /** A project's name as GitHub takes it. */
    fun suggest(project: String): String =
        Normalizer.normalize(project, Normalizer.Form.NFD).replace(Regex("\\p{M}+"), "")
            .replace(Regex("[^A-Za-z0-9._-]+"), "-").trim('-', '.').ifEmpty { "jogo" }

    /** The address, if it is at GitHub and nothing in it says otherwise. */
    fun checked(url: String): URL {
        val u = try {
            URL(url)
        } catch (e: MalformedURLException) {
            null
        }
        val odd = url.any { it == '\\' || it == '@' || it.isWhitespace() || it.isISOControl() }
        if (u == null || odd || u.protocol != "https" || u.host !in listOf(SITE, API) || u.port != -1 || u.userInfo != null) {
            throw ProjectException("Este endereço não é do GitHub, e o app só se conecta a ele")
        }
        return u
    }
}
