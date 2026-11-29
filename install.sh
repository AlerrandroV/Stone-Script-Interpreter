#!/usr/bin/env bash
# Compila e instala o mindstone (interpretador StoneScript).
#
#   ./install.sh                     instala em ~/.local (sem precisar de root)
#   ./install.sh --prefix /usr/local instala para todos os usuários (usa sudo)
#   ./install.sh --uninstall         remove o que foi instalado
#
# Rode ./install.sh --help para ver todas as opções.

set -euo pipefail

# ------------------------------------------------------------------ opções

SOURCE_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$SOURCE_DIR/build-release"
PREFIX=""
RUN_TESTS=1
UNINSTALL=0
JOBS=""

usage() {
    cat <<'EOF'
uso: ./install.sh [opções]

  --prefix PASTA   onde instalar (padrão: ~/.local; como root: /usr/local)
  --build-dir PASTA
                   pasta de compilação (padrão: build-release, dentro do projeto)
  --jobs N         compilações em paralelo (padrão: número de processadores)
  --no-tests       não roda os testes antes de instalar
  --uninstall      remove o mindstone instalado nesse prefixo
  -h, --help       esta ajuda

Instala:
  PREFIXO/bin/mindstone
  PREFIXO/share/mindstone/examples/   (jogos de exemplo)
  PREFIXO/share/doc/mindstone/        (README e especificação)
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --prefix)
            [[ $# -ge 2 ]] || { echo "install.sh: --prefix precisa de uma pasta" >&2; exit 2; }
            PREFIX="$2"; shift 2 ;;
        --prefix=*) PREFIX="${1#*=}"; shift ;;
        --build-dir)
            [[ $# -ge 2 ]] || { echo "install.sh: --build-dir precisa de uma pasta" >&2; exit 2; }
            BUILD_DIR="$2"; shift 2 ;;
        --build-dir=*) BUILD_DIR="${1#*=}"; shift ;;
        --jobs)
            [[ $# -ge 2 ]] || { echo "install.sh: --jobs precisa de um número" >&2; exit 2; }
            JOBS="$2"; shift 2 ;;
        --jobs=*) JOBS="${1#*=}"; shift ;;
        --no-tests) RUN_TESTS=0; shift ;;
        --uninstall) UNINSTALL=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) echo "install.sh: opção desconhecida: $1" >&2; usage >&2; exit 2 ;;
    esac
done

if [[ -z "$PREFIX" ]]; then
    if [[ "$(id -u)" -eq 0 ]]; then PREFIX="/usr/local"; else PREFIX="$HOME/.local"; fi
fi
# Caminho absoluto, mesmo que a pasta ainda não exista.
case "$PREFIX" in
    /*) ;;
    *) PREFIX="$PWD/$PREFIX" ;;
esac
if [[ -z "$JOBS" ]]; then
    JOBS="$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)"
fi

# ----------------------------------------------------------------- saída

if [[ -t 1 ]]; then
    BOLD=$'\033[1m'; GREEN=$'\033[32m'; YELLOW=$'\033[33m'; RED=$'\033[31m'; RESET=$'\033[0m'
else
    BOLD=""; GREEN=""; YELLOW=""; RED=""; RESET=""
fi
step() { echo "${BOLD}==>${RESET} $*"; }
warn() { echo "${YELLOW}aviso:${RESET} $*" >&2; }
die()  { echo "${RED}erro:${RESET} $*" >&2; exit 1; }

# Usa sudo só quando o prefixo não pode ser escrito pelo usuário atual.
SUDO=""
need_sudo_for() {
    local dir="$1"
    # Sobe até a primeira pasta que já existe.
    while [[ ! -e "$dir" ]]; do dir="$(dirname "$dir")"; done
    if [[ ! -w "$dir" ]]; then
        command -v sudo >/dev/null 2>&1 || die "sem permissão para escrever em $PREFIX e o sudo não está disponível. Use --prefix com uma pasta sua, como ~/.local."
        SUDO="sudo"
        step "$PREFIX precisa de permissão de administrador; o sudo vai pedir sua senha."
    fi
}

# ------------------------------------------------------------- desinstalar

if [[ "$UNINSTALL" -eq 1 ]]; then
    need_sudo_for "$PREFIX"
    removed=0
    for path in "$PREFIX/bin/mindstone"; do
        if [[ -e "$path" ]]; then $SUDO rm -f "$path"; echo "removido: $path"; removed=1; fi
    done
    for dir in "$PREFIX/share/mindstone" "$PREFIX/share/doc/mindstone"; do
        if [[ -d "$dir" ]]; then $SUDO rm -rf "$dir"; echo "removido: $dir"; removed=1; fi
    done
    if [[ "$removed" -eq 0 ]]; then
        echo "nada para remover em $PREFIX"
    else
        echo "${GREEN}mindstone removido.${RESET}"
    fi
    data_dir="${XDG_DATA_HOME:-$HOME/.local/share}/mindstone"
    if [[ -d "$data_dir" ]]; then
        echo "Os dados salvos pelos jogos (storage) continuam em $data_dir."
        echo "Apague essa pasta manualmente se não precisar mais deles."
    fi
    exit 0
fi

# ------------------------------------------------------------ dependências

# Sugere o comando de instalação de pacotes da distribuição.
package_hint() {
    local what="$1"  # build | readline
    if command -v apt-get >/dev/null 2>&1; then
        [[ "$what" == build ]] && echo "sudo apt-get install cmake g++ make" || echo "sudo apt-get install libreadline-dev"
    elif command -v dnf >/dev/null 2>&1; then
        [[ "$what" == build ]] && echo "sudo dnf install cmake gcc-c++ make" || echo "sudo dnf install readline-devel"
    elif command -v pacman >/dev/null 2>&1; then
        [[ "$what" == build ]] && echo "sudo pacman -S cmake gcc make" || echo "sudo pacman -S readline"
    elif command -v zypper >/dev/null 2>&1; then
        [[ "$what" == build ]] && echo "sudo zypper install cmake gcc-c++ make" || echo "sudo zypper install readline-devel"
    elif command -v apk >/dev/null 2>&1; then
        [[ "$what" == build ]] && echo "sudo apk add cmake g++ make" || echo "sudo apk add readline-dev"
    elif command -v brew >/dev/null 2>&1; then
        [[ "$what" == build ]] && echo "brew install cmake" || echo "brew install readline"
    fi
}

step "Verificando dependências"
missing=()
command -v cmake >/dev/null 2>&1 || missing+=("cmake")
if ! command -v c++ >/dev/null 2>&1 && ! command -v g++ >/dev/null 2>&1 && ! command -v clang++ >/dev/null 2>&1; then
    missing+=("compilador C++17 (g++ ou clang++)")
fi
if ! command -v make >/dev/null 2>&1 && ! command -v ninja >/dev/null 2>&1; then
    missing+=("make ou ninja")
fi
if [[ ${#missing[@]} -gt 0 ]]; then
    echo "${RED}Faltam:${RESET} ${missing[*]}" >&2
    hint="$(package_hint build)"
    [[ -n "$hint" ]] && echo "Para instalar: $hint" >&2
    exit 1
fi

cmake_version="$(cmake --version | head -n1 | grep -oE '[0-9]+\.[0-9]+' | head -n1)"
if [[ -n "$cmake_version" ]]; then
    major="${cmake_version%%.*}"; minor="${cmake_version#*.}"
    if (( major < 3 || (major == 3 && minor < 16) )); then
        die "é preciso CMake 3.16 ou mais novo (encontrado: $cmake_version)"
    fi
fi

# A readline é opcional: sem ela o console funciona, mas sem histórico.
have_readline=0
for dir in /usr/include /usr/local/include /opt/homebrew/include /opt/homebrew/opt/readline/include; do
    [[ -f "$dir/readline/readline.h" ]] && have_readline=1
done
if [[ "$have_readline" -eq 0 ]]; then
    warn "readline não encontrada: o console vai funcionar, mas sem histórico nem edição de linha."
    hint="$(package_hint readline)"
    [[ -n "$hint" ]] && echo "       Para ter esses recursos, instale com: $hint e rode este script de novo." >&2
fi

# ---------------------------------------------------------------- compilar

step "Configurando (prefixo: $PREFIX)"
cmake -S "$SOURCE_DIR" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIX" >/dev/null

step "Compilando com $JOBS processo(s)"
cmake --build "$BUILD_DIR" -j "$JOBS"

if [[ "$RUN_TESTS" -eq 1 ]]; then
    step "Rodando os testes"
    if ! ctest --test-dir "$BUILD_DIR" --output-on-failure; then
        die "os testes falharam; nada foi instalado. Use --no-tests para instalar mesmo assim."
    fi
fi

# ---------------------------------------------------------------- instalar

need_sudo_for "$PREFIX"
step "Instalando"
$SUDO cmake --install "$BUILD_DIR"

installed="$PREFIX/bin/mindstone"
"$installed" --version >/dev/null 2>&1 || die "o mindstone foi copiado, mas não executou: $installed"

echo
echo "${GREEN}Pronto!${RESET} $("$installed" --version) instalado em $installed"
echo "Exemplos em $PREFIX/share/mindstone/examples"
echo

case ":$PATH:" in
    *":$PREFIX/bin:"*)
        echo "Experimente:"
        echo "  mindstone                                          # console"
        echo "  mindstone $PREFIX/share/mindstone/examples/snake.ss   # jogo"
        ;;
    *)
        warn "$PREFIX/bin não está no seu PATH."
        echo "Para usar só 'mindstone', adicione esta linha ao seu ~/.bashrc (ou ~/.zshrc):"
        echo
        echo "  export PATH=\"$PREFIX/bin:\$PATH\""
        echo
        echo "Depois abra um novo terminal. Enquanto isso, use o caminho completo:"
        echo "  $installed"
        ;;
esac
