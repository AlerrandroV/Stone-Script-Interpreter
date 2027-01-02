// The `mindstone` and `git` commands inside the terminal's Linux. They ask the
// app, which is listening (LinuxTerminal.kt), and show its answer.
//
// Asking: the folder, how many arguments, and each of them, all ending in a
// zero. Then, for `run`, what is typed; a zero is the end of it. Answering:
// text, a zero, and the exit status in one byte. Closing the connection, as
// Ctrl+C does, stops the command.
#include <errno.h>
#include <poll.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

static int app;

static void fail(const char *message) {
  fprintf(stderr, "mindstone: %s\n", message);
  exit(1);
}

static void put(int to, const char *data, size_t size) {
  while (size > 0) {
    ssize_t n = write(to, data, size);
    if (n < 0 && errno == EINTR) continue;
    if (n <= 0) exit(1);
    data += n;
    size -= (size_t)n;
  }
}

static void put_word(const char *word) { put(app, word, strlen(word) + 1); }

int main(int argc, char **argv) {
  const char *name = strrchr(argv[0], '/');
  name = name ? name + 1 : argv[0];
  const int git = strcmp(name, "git") == 0;
  // The app's own is for when Alpine's is not installed.
  if (git) execv("/usr/bin/git", argv);

  struct sockaddr_un address = {.sun_family = AF_UNIX};
  const char *where = getenv("MINDSTONE_SOCKET");
  if (!where || !*where || strlen(where) + 1 > sizeof address.sun_path) fail("só funciona no terminal do app");
  strcpy(address.sun_path + 1, where);  // the zero before it: a name that is not a file
  app = socket(AF_UNIX, SOCK_STREAM, 0);
  const socklen_t size = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + strlen(where));
  if (app < 0 || connect(app, (struct sockaddr *)&address, size) < 0) fail("o app não respondeu; abra o terminal de novo");

  char buffer[4096];
  if (!getcwd(buffer, sizeof buffer)) fail("esta pasta não existe mais");
  put_word(buffer);
  char count[16];
  snprintf(count, sizeof count, "%d", argc - 1 + git);
  put_word(count);
  if (git) put_word("git");
  for (int i = 1; i < argc; i++) put_word(argv[i]);

  // Only `run` reads, or `while read f; do mindstone check $f; done` would lose its lines.
  int typing = !git && argc > 1 && strcmp(argv[1], "run") == 0;
  for (;;) {
    struct pollfd both[2] = {{.fd = app, .events = POLLIN}, {.fd = typing ? 0 : -1, .events = POLLIN}};
    if (poll(both, 2, -1) < 0) {
      if (errno == EINTR) continue;
      return 1;
    }
    if (both[0].revents) {
      const ssize_t n = read(app, buffer, sizeof buffer);
      if (n <= 0) fail("o app fechou a conexão");
      const char *end = memchr(buffer, 0, (size_t)n);
      put(1, buffer, end ? (size_t)(end - buffer) : (size_t)n);
      if (end) {
        unsigned char status = 1;
        if (end + 1 < buffer + n) status = (unsigned char)end[1];
        else if (read(app, &status, 1) != 1) status = 1;
        return status;
      }
    }
    if (both[1].revents) {
      ssize_t n = read(0, buffer, sizeof buffer);
      if (n <= 0) {
        typing = 0;
        put(app, "", 1);
        continue;
      }
      size_t kept = 0;
      for (ssize_t i = 0; i < n; i++)
        if (buffer[i]) buffer[kept++] = buffer[i];
      put(app, buffer, kept);
    }
  }
}
