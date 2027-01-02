// mindstone: runs StoneScript files in the terminal, or opens a console.
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "stone/bundle.hpp"
#include "stone/console.hpp"
#include "stone/fetch.hpp"
#include "stone/http_curl.hpp"
#include "stone/image_convert.hpp"
#include "stone/lexer.hpp"
#include "stone/packages.hpp"
#include "stone/parser.hpp"
#include "stone/runtime.hpp"
#include "stone/source.hpp"
#include "stone/terminal_runner.hpp"
#include "stone/window_runner.hpp"

using namespace stone;

namespace {

int usage(std::ostream& os, int code) {
    os << "uso: mindstone [opções] [arquivo.ss] [argumentos]\n"
          "\n"
          "  mindstone                abre o console\n"
          "  mindstone jogo.ss        roda o script no terminal (Esc sai)\n"
          "  mindstone build jogo.ss  gera um executável com o jogo dentro\n"
          "                           (veja mindstone build --help)\n"
          "  mindstone image foto.png transforma uma imagem em código (veja\n"
          "                           mindstone image --help)\n"
          "  mindstone pkg COMANDO    instala pacotes (veja mindstone pkg help)\n"
          "\n"
          "opções:\n"
          "  --window                 abre o jogo numa janela em vez do terminal\n"
          "  --text                   roda uma vez, sem tela: cada > é uma linha na saída\n"
          "  --files PASTA            pasta em que o script lê e grava com file (padrão:\n"
          "                           uma dele, junto do storage)\n"
          "  --                       o que vem depois é do script, em sys.args\n"
          "  --screenshot ARQ         com --window e --frames: salva o último frame (BMP)\n"
          "  --audio ARQ              com --frames: salva o som do jogo (WAV)\n"
          "  --check                  só verifica a sintaxe\n"
          "  --frames N               roda N frames sem terminal e imprime a tela final\n"
          "  --press F:AÇÃO           com --frames: aperta AÇÃO no frame F (ex.: 3:left)\n"
          "  --width N, --height N    tamanho inicial da tela (config.width/height)\n"
          "  --fps N                  frames por segundo iniciais (config.fps)\n"
          "  --seed N                 semente fixa para rng, rngf e color.Random\n"
          "  -I PASTA                 pasta extra onde procurar import/new\n"
          "  --storage PASTA          onde o storage é salvo\n"
          "  --no-storage             storage só em memória\n"
          "  --ast, --tokens          ferramentas de depuração do parser\n"
          "  --version, --help\n"
          "\n"
          "teclas: setas ou WASD; Enter/Espaço = primary; x = back; q/e = ability1/2;\n"
          "        z/c = bumpL/bumpR\n";
    return code;
}

int build_usage(std::ostream& os, int code) {
    os << "uso: mindstone build [opções] jogo.ss\n"
          "\n"
          "Gera um executável que roda o jogo direto, sem precisar do mindstone\n"
          "instalado. Leva junto o script e todos os que ele importa (import/new).\n"
          "\n"
          "opções:\n"
          "  -o ARQUIVO               onde salvar (padrão: o nome do script, na mesma pasta)\n"
          "  --name NOME              nome do jogo e da pasta do storage (padrão: o do script)\n"
          "  --terminal               o jogo abre no terminal (padrão: numa janela)\n"
          "  --text                   um programa sem tela, que roda uma vez e termina\n"
          "  --app                    gera Nome.app (o padrão para macOS, exceto com --terminal)\n"
          "  --runtime ARQUIVO        mindstone de outro sistema, para gerar o jogo para ele\n"
          "                           (padrão: este mindstone, para este sistema)\n"
          "  -I PASTA                 pasta extra onde procurar import/new\n"
          "  --add CAMINHO            leva um arquivo ou pasta para o jogo ler com file.Read\n"
          "\n"
          "Web (com --runtime mindstone-web.html): gera uma página .html com o jogo, que\n"
          "abre em qualquer navegador, inclusive no celular.\n"
          "\n"
          "Android (com --runtime mindstone.apk):\n"
          "  --key ARQUIVO            chave de assinatura em PEM (padrão: uma chave do\n"
          "                           mindstone, criada no primeiro uso)\n"
          "  --package NOME           identificador do app (padrão: io.github.mindstone.game.NOME)\n"
          "  --version-code N         número da versão; cada atualização precisa de um maior\n"
          "  --version-name TEXTO     versão mostrada ao usuário\n"
          "  --icon ARQUIVO           ícone do app: um PNG quadrado, de 432x432 por exemplo\n"
          "\n"
          "Os mindstone de cada sistema estão nos Releases do projeto no GitHub.\n";
    return code;
}

int image_usage(std::ostream& os, int code) {
    os << "uso: mindstone image [opções] imagem.png [mais.png ...]\n"
          "\n"
          "Transforma uma imagem em um script que a desenha com caracteres: cada um\n"
          "mostra 2x4 pontos em duas cores. Várias imagens do mesmo tamanho são os\n"
          "quadros de uma animação, na ordem em que aparecem.\n"
          "\n"
          "opções:\n"
          "  -o ARQUIVO               onde salvar (padrão: o nome da imagem, com .ss)\n"
          "  --width N                largura em caracteres, até 500 (padrão: um ponto para\n"
          "                           cada pixel)\n"
          "  --colors N               número de cores, de 2 a 63 (padrão: 63)\n"
          "\n"
          "No jogo:\n"
          "  var heroi = import heroi\n"
          "  heroi.Draw(10, 5)\n";
    return code;
}

// Where mindstone keeps its data: $XDG_DATA_HOME/mindstone or
// ~/.local/share/mindstone; on Windows, %LOCALAPPDATA%/mindstone.
std::string data_dir() {
#ifdef _WIN32
    if (const char* local = std::getenv("LOCALAPPDATA"); local && *local) return std::string(local) + "/mindstone";
    if (const char* app = std::getenv("APPDATA"); app && *app) return std::string(app) + "/mindstone";
#else
    if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && *xdg) return std::string(xdg) + "/mindstone";
    if (const char* home = std::getenv("HOME"); home && *home) return std::string(home) + "/.local/share/mindstone";
#endif
    return "";
}

std::string default_storage_dir() {
    std::string base = data_dir();
    return base.empty() ? base : base + "/storage";
}

std::string global_packages_dir() {
    std::string base = data_dir();
    return base.empty() ? base : base + "/packages";
}

int pkg_main(int argc, char** argv) {
    pkg::Options o;
    o.project_dir = ".";
    if (const char* idx = std::getenv("MINDSTONE_INDEX"); idx && *idx) o.index_url = idx;
    o.fetch = fetch_with_curl;
    std::vector<std::string> args;
    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "-g" || a == "--global") {
            o.packages_dir = global_packages_dir();
            if (o.packages_dir.empty()) {
                std::cerr << "mindstone pkg: não sei onde fica a pasta de dados (defina HOME)\n";
                return 2;
            }
        } else {
            args.push_back(a);
        }
    }
    return pkg::run_command(args, o, std::cout, std::cerr);
}

int build_main(int argc, char** argv) {
    BuildOptions b;
    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        auto need = [&](const char* what) -> std::string {
            if (i + 1 >= argc) {
                std::cerr << "mindstone build: " << a << " precisa de " << what << "\n";
                std::exit(2);
            }
            return argv[++i];
        };
        if (a == "--help" || a == "-h") return build_usage(std::cout, 0);
        if (a == "-o") b.output = need("um arquivo");
        else if (a == "--name") b.name = need("um nome");
        else if (a == "--runtime") b.runtime = need("um arquivo");
        else if (a == "--terminal") b.terminal = true;
        else if (a == "--text") b.text = b.terminal = true;
        else if (a == "--app") b.app = true;
        else if (a == "-I") b.search_paths.push_back(need("uma pasta"));
        else if (a == "--add") b.add.push_back(need("um arquivo ou uma pasta"));
        else if (a == "--key") b.key = need("um arquivo");
        else if (a == "--package") b.package = need("um nome");
        else if (a == "--icon") b.icon = need("um arquivo");
        else if (a == "--version-name") b.version_name = need("um texto");
        else if (a == "--version-code") {
            std::string v = need("um número");
            char* end = nullptr;
            long n = std::strtol(v.c_str(), &end, 10);
            if (v.empty() || *end || n < 1 || n > 2100000000) {
                std::cerr << "mindstone build: --version-code precisa de um número de 1 a 2100000000\n";
                return 2;
            }
            b.version_code = n;
        }
        else if (!a.empty() && a[0] == '-') {
            std::cerr << "mindstone build: opção desconhecida '" << a << "'\n";
            return build_usage(std::cerr, 2);
        } else if (b.script.empty()) b.script = a;
        else return build_usage(std::cerr, 2);
    }
    if (b.script.empty()) return build_usage(std::cerr, 2);
    if (std::string base = data_dir(); !base.empty()) b.default_key = base + "/android-key.pem";
    if (std::string g = global_packages_dir(); !g.empty()) b.search_paths.push_back(g);
    return build_game(b, argv[0], std::cout, std::cerr);
}

bool read_file(const std::string& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    out.assign(std::istreambuf_iterator<char>(in), {});
    return true;
}

int image_main(int argc, char** argv) {
    ImageOptions o;
    std::string output, bytes, error;
    std::vector<std::string> files;
    const auto fail = [](const std::string& why) {
        std::cerr << "mindstone image: " << why << "\n";
        return 1;
    };
    for (int i = 2; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--help" || a == "-h") return image_usage(std::cout, 0);
        if (a == "-o" || a == "--width" || a == "--colors") {
            if (i + 1 >= argc) {
                std::cerr << "mindstone image: " << a << " precisa de " << (a == "-o" ? "um arquivo" : "um número") << "\n";
                return 2;
            }
            const char* v = argv[++i];
            if (a == "-o") {
                output = v;
                continue;
            }
            char* end = nullptr;
            const long n = std::strtol(v, &end, 10);
            const bool wide = a == "--width";
            if (!*v || *end || n < (wide ? 1 : 2) || n > (wide ? 500 : 63)) {
                std::cerr << "mindstone image: " << a << " precisa de um número de " << (wide ? "1 a 500" : "2 a 63") << "\n";
                return 2;
            }
            (wide ? o.width : o.colors) = static_cast<int>(n);
        } else if (a.size() > 1 && a[0] == '-') {
            std::cerr << "mindstone image: opção desconhecida '" << a << "'\n";
            return image_usage(std::cerr, 2);
        } else {
            files.push_back(a);
        }
    }
    if (files.empty()) return image_usage(std::cerr, 2);
    std::vector<Pixels> frames(files.size());
    for (std::size_t i = 0; i < files.size(); ++i) {
        if (!read_file(files[i], bytes)) return fail("não consegui ler " + files[i]);
        if (!read_png(bytes, frames[i], error)) return fail(files[i] + ": " + error);
    }
    const bool chosen = !output.empty();
    o.name = image_name(chosen ? output : files[0], !chosen && files.size() > 1);
    if (!chosen) output = o.name + ".ss";
    // A script of the game with the name of the picture is not lost.
    if (!chosen && read_file(output, bytes) && bytes.substr(0, bytes.find('\n')).find(kImageMark) == std::string::npos) {
        return fail(output + " já existe e não é uma imagem: escolha outro nome com -o");
    }
    std::string script;
    if (!convert_images(frames, o, script, error)) return fail(error);
    std::ofstream out(output, std::ios::binary);
    if (!(out << script) || !out.flush()) return fail("não consegui gravar " + output);
    std::cout << output << ": " << script.substr(script.find(": ") + 2, script.find(kImageMark) - script.find(": ") - 4) << ", "
              << (script.size() + 1023) / 1024 << " KB\n";
    return 0;
}

void print_tokens(const SourceFile& src) {
    for (const auto& line : src.lines) {
        std::cout << line.line() << ": [" << line.indent.size() << "] " << src.expand(line.text) << '\n';
        if (is_raw_statement(line.text)) {
            std::cout << "    (texto cru)\n";
            continue;
        }
        for (const auto& t : lex_line(line.text)) {
            if (t.kind == Tok::End) break;
            std::cout << "    " << to_string(t.kind) << " '" << t.text << "'\n";
        }
    }
}

bool parse_number(const char* s, long& out) {
    char* end = nullptr;
    out = std::strtol(s, &end, 10);
    return end && *end == '\0' && end != s;
}

// Runs a loaded game in a window, in the terminal or headless (--frames).
int play(Runtime& rt, bool window, long frames, const std::vector<Runtime::Press>& presses,
         const std::string& screenshot, const std::string& audio, bool bundled) {
    if (!audio.empty() && (window || frames < 0)) {
        std::cerr << "mindstone: --audio precisa de --frames, sem --window\n";
        return 2;
    }
    CurlTransport network(rt.http());
    rt.set_network(true);
    rt.serve_http = [&] {
        network.serve();
        // --frames does not wait between frames, but the answers take time.
        if (frames >= 0 && network.busy()) std::this_thread::sleep_for(std::chrono::milliseconds(1000 / rt.config().fps));
    };
    if (window) {
        WindowOptions wo;
        wo.frames = frames;
        wo.screenshot = screenshot;
        std::string error;
        int code = run_in_window(rt, wo, error);
        if (code >= 0) return code;
        // No display (an SSH session, a server): a packaged game falls back
        // to the terminal; asking for --window explicitly is an error.
        if (!bundled || frames >= 0) {
            std::cerr << "mindstone: não foi possível abrir a janela: " << error << "\n";
            return 1;
        }
    }
    if (!screenshot.empty()) {
        std::cerr << "mindstone: --screenshot precisa de --window\n";
        return 2;
    }
    if (frames >= 0) {
        if (audio.empty()) return rt.run_headless(frames, presses, std::cout, std::cerr);
        rt.set_audio_output(Runtime::AudioOutput::Waiting);  // the file is the output
        rt.record_audio();
        const int code = rt.run_headless(frames, presses, std::cout, std::cerr);
        Sound sound;
        sound.channels = 2;
        for (std::int16_t v : rt.recorded_audio()) sound.data.push_back(static_cast<float>(v) / 32768);
        std::ofstream file(audio, std::ios::binary);
        file << write_wav(sound);
        file.close();
        if (!file) {
            std::cerr << "mindstone: não foi possível gravar " << audio << "\n";
            return 1;
        }
        return code;
    }
    return run_in_terminal(rt);
}

// A program without a screen: what it prints goes to the output, and can go to
// a file or to another program.
int run_text(Runtime& rt) {
    CurlTransport network(rt.http());
    rt.set_network(true);
    rt.serve_http = [&] { network.serve(); };
    return rt.run_text(std::cerr);
}

} // namespace

int main(int argc, char** argv) {
    // A game made by `mindstone build` carries its scripts at the end of the
    // executable: run that game instead of the console.
    Bundle bundle;
    bool bundled = false;
    {
        std::string error;
        const std::string self = self_executable_path(argv[0]);
        bundled = read_bundle_from_file(self, bundle, error);
        // In a macOS app the game sits next to the program, in
        // Contents/Resources, so the program keeps its code signature.
        if (!bundled && error.empty()) {
            const std::string app_game = app_bundle_game_path(self);
            if (!app_game.empty()) bundled = read_bundle_from_file(app_game, bundle, error);
        }
        if (!error.empty()) {
            std::cerr << argv[0] << ": " << error << "\n";
            return 1;
        }
    }
    if (!bundled && argc >= 2 && std::strcmp(argv[1], "build") == 0) return build_main(argc, argv);
    if (!bundled && argc >= 2 && std::strcmp(argv[1], "image") == 0) return image_main(argc, argv);
    if (!bundled && argc >= 2 && std::strcmp(argv[1], "pkg") == 0) return pkg_main(argc, argv);

    Runtime::Options opts;
    opts.storage_dir = default_storage_dir();
    if (bundled) {
        // Each game keeps its storage apart from the others and from scripts
        // run with mindstone.
        std::string base = data_dir();
        opts.storage_dir = base.empty() ? base : base + "/games/" + bundle.storage_id();
    }
    std::string mode = "run";
    std::string path;
    long frames = -1;
    std::vector<Runtime::Press> presses;
    std::optional<bool> window_flag;  // --window / --terminal
    std::string screenshot;
    std::string audio;
    bool text_mode = bundled && bundle.mode == "text", plain = false;  // plain: after "--"

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (plain || a.empty() || a[0] != '-' || a == "-") {
            if (!bundled && path.empty()) path = a;
            else opts.args.push_back(a);
            continue;
        }
        if (a == "--") {
            plain = true;
            continue;
        }
        auto need = [&](const char* what) -> const char* {
            if (i + 1 >= argc) {
                std::cerr << "mindstone: " << a << " precisa de " << what << "\n";
                std::exit(2);
            }
            return argv[++i];
        };
        auto number = [&](const char* what) {
            long v;
            const char* s = need(what);
            if (!parse_number(s, v)) {
                std::cerr << "mindstone: " << a << " espera um número, recebeu '" << s << "'\n";
                std::exit(2);
            }
            return v;
        };
        if (bundled) {
            // The game's own options; the script and its folders are fixed.
            bool allowed = a == "--help" || a == "-h" || a == "--version" || a == "--frames" || a == "--press" ||
                           a == "--width" || a == "--height" || a == "--fps" || a == "--seed" ||
                           a == "--storage" || a == "--no-storage" || a == "--window" || a == "--terminal" ||
                           a == "--screenshot" || a == "--audio" || a == "--text" || a == "--files";
            if (a == "--help" || a == "-h") {
                std::cout << bundle.name << ": jogo feito com mindstone " << kVersion
                          << "\n\nopções: --window, --terminal, --frames N, --press F:AÇÃO, --seed N,\n"
                             "        --width N, --height N, --fps N, --storage PASTA, --no-storage, --version,\n"
                             "        --text, --files PASTA\nas outras palavras, e o que vem depois de --, são do jogo\n";
                return 0;
            }
            if (!allowed) {
                std::cerr << bundle.name << ": opção desconhecida '" << a << "' (para o jogo, escreva depois de --; veja --help)\n";
                return 2;
            }
        }
        if (a == "--help" || a == "-h") return usage(std::cout, 0);
        if (a == "--version") {
            std::cout << "mindstone " << kVersion << (window_runtime_built() ? " (terminal e janela)" : " (terminal)")
                      << "\n";
            return 0;
        }
        if (a == "--check" || a == "--ast" || a == "--tokens") mode = a.substr(2);
        else if (a == "--window") window_flag = true;
        else if (a == "--terminal") window_flag = text_mode = false;
        else if (a == "--text") text_mode = true;
        else if (a == "--files") opts.files_dir = need("uma pasta");
        else if (a == "--screenshot") screenshot = need("um arquivo");
        else if (a == "--audio") audio = need("um arquivo");
        else if (a == "--frames") frames = number("um número de frames");
        else if (a == "--width") opts.config.width = static_cast<int>(number("um número"));
        else if (a == "--height") opts.config.height = static_cast<int>(number("um número"));
        else if (a == "--fps") opts.config.fps = static_cast<int>(number("um número"));
        else if (a == "--seed") opts.seed = static_cast<std::uint32_t>(number("um número"));
        else if (a == "-I") opts.search_paths.push_back(need("uma pasta"));
        else if (a == "--storage") opts.storage_dir = need("uma pasta");
        else if (a == "--no-storage") opts.storage_dir.clear();
        else if (a == "--press") {
            std::string spec = need("FRAME:AÇÃO");
            std::size_t colon = spec.find(':');
            long f;
            int action = -1;
            if (colon != std::string::npos && parse_number(spec.substr(0, colon).c_str(), f)) {
                for (int k = 0; k < Keys::kCount; ++k) {
                    if (spec.substr(colon + 1) == Keys::name(k)) action = k;
                }
            }
            if (action < 0) {
                std::cerr << "mindstone: --press espera FRAME:AÇÃO (left, right, up, down, primary, back, "
                             "ability1, ability2, bumpL, bumpR), recebeu '" << spec << "'\n";
                return 2;
            }
            presses.push_back(Runtime::Press{f, action});
        } else {
            std::cerr << "mindstone: opção desconhecida '" << a << "'" << (path.empty() ? "" : " (para o script, escreva depois de --)") << "\n";
            return path.empty() ? usage(std::cerr, 2) : 2;
        }
    }
    if (text_mode && (window_flag.value_or(false) || frames >= 0 || !screenshot.empty() || !audio.empty())) {
        std::cerr << "mindstone: --text não combina com --window, --frames, --screenshot e --audio\n";
        return 2;
    }
    if (std::error_code ec; !opts.files_dir.empty() && !std::filesystem::is_directory(opts.files_dir, ec)) {
        std::cerr << "mindstone: --files: '" << opts.files_dir << "' não é uma pasta\n";
        return 1;
    }
    if (text_mode) {
        opts.text_out = [](const std::string& line) { std::cout << line << '\n'; };
        opts.text_in = [](const std::string& question, std::string& line) {
            std::cout << question << std::flush;
            return static_cast<bool>(std::getline(std::cin, line));
        };
    }

    // A packaged game opens in a window unless it was built for the terminal;
    // with --frames (tests) it runs headless unless --window is given.
    const bool window = window_flag.value_or(bundled && bundle.mode != "terminal" && frames < 0);

    if (bundled) {
        opts.files = std::make_shared<const std::map<std::string, std::string>>(bundle.files);
        Runtime rt(opts);
        std::string main = Interpreter::kBundlePrefix + bundle.main;
        Diagnostics diags(bundle.main);
        if (!rt.load_text(main, bundle.files.at(bundle.main), diags)) {
            diags.print(std::cerr);
            return 1;
        }
        if (rt.config().title.empty() || rt.config().title == bundle.main) rt.config().title = bundle.name;
        return text_mode ? run_text(rt) : play(rt, window, frames, presses, screenshot, audio, bundled);
    }

    // Packages installed with -g, after the script's own packages/ folder.
    if (std::string g = global_packages_dir(); !g.empty()) opts.search_paths.push_back(g);

    if (path.empty() && text_mode) {
        std::cerr << "mindstone: --text precisa de um script\n";
        return 2;
    }
    if (mode != "run" && !opts.args.empty()) return usage(std::cerr, 2);
    if (path.empty()) {
        if (mode != "run" || frames >= 0) return usage(std::cerr, 2);
        opts.search_paths.insert(opts.search_paths.begin(), "packages");  // the console's folder is the current one
        return run_console(opts);
    }

    std::string text;
    if (!read_file(path, text)) {
        std::cerr << "mindstone: não foi possível abrir " << path << "\n";
        return 1;
    }
    Diagnostics diags(path);

    if (mode == "tokens" || mode == "ast" || mode == "check") {
        SourceFile src = split_lines(text, diags);
        if (mode == "tokens") {
            print_tokens(src);
        } else {
            Script script = parse(src, diags);
            if (mode == "ast" && !diags.has_errors()) std::cout << dump(script) << '\n';
        }
        diags.print(std::cerr);
        return diags.has_errors() ? 1 : 0;
    }

    Runtime rt(opts);
    if (!rt.load_file(path, diags)) {
        diags.print(std::cerr);
        return 1;
    }
    return text_mode ? run_text(rt) : play(rt, window, frames, presses, screenshot, audio, false);
}
