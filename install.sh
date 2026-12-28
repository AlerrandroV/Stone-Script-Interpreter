#!/usr/bin/env bash
# Instala o mindstone (interpretador StoneScript).
#
# Primeiro tenta o binário pronto do último Release do GitHub para este
# sistema e arquitetura. Se não houver binário, se o download falhar ou se o
# binário não funcionar nesta máquina, compila a partir do código-fonte.
#
#   ./install.sh                     instala em ~/.local (sem precisar de root)
#   ./install.sh --prefix /usr/local instala para todos os usuários (usa sudo)
#   ./install.sh --from-source       compila sem tentar o binário pronto
#   ./install.sh --uninstall         remove o que foi instalado
#
# Também funciona sem clonar o repositório:
#   curl -fsSL https://raw.githubusercontent.com/AlerrandroV/Stone-Script-Interpreter/main/install.sh | bash
#
# Rode ./install.sh --help para ver todas as opções.

set -euo pipefail

REPO="AlerrandroV/Stone-Script-Interpreter"
# Podem ser trocados para testes ou espelhos.
RELEASES_URL="${MINDSTONE_RELEASES_URL:-https://github.com/$REPO/releases}"
REPO_URL="${MINDSTONE_REPO_URL:-https://github.com/$REPO.git}"

# ------------------------------------------------------------------ opções

# Pasta do código-fonte: a do script, se ele estiver dentro de um clone.
# Rodando por "curl | bash" não há pasta, e o código só é baixado se for
# preciso compilar.
SOURCE_DIR=""
script_path="${BASH_SOURCE[0]:-}"
if [[ -n "$script_path" && -f "$script_path" ]]; then
    dir="$(cd "$(dirname "$script_path")" && pwd)"
    if [[ -f "$dir/CMakeLists.txt" && -d "$dir/src" ]]; then SOURCE_DIR="$dir"; fi
fi

BUILD_DIR=""
# No Termux, PREFIX é a pasta do sistema, e o CMake a lê do ambiente: por isso
# a pasta de instalação tem outro nome aqui.
DEST=""
VERSION=""
RUN_TESTS=""
TERMUX=0
if [[ -n "${TERMUX_VERSION:-}" || "${PREFIX:-}" == */com.termux/files/usr ]]; then TERMUX=1; fi
UNINSTALL=0
FROM_SOURCE=0
BINARY_ONLY=0
JOBS=""

usage() {
    cat <<'EOF'
uso: ./install.sh [opções]

  --prefix PASTA   onde instalar (padrão: ~/.local; como root: /usr/local;
                   no Termux: a pasta dele, que já está no PATH)
  --version TAG    versão do Release a usar, como v0.1.0 (padrão: a última)
  --from-source    compila sem tentar o binário pronto
  --binary-only    só o binário pronto; falha em vez de compilar
  --build-dir PASTA
                   pasta de compilação (padrão: build-release, no código-fonte)
  --jobs N         compilações em paralelo (padrão: número de processadores)
  --no-tests       não roda os testes antes de instalar (só ao compilar)
  --tests          roda os testes também no Termux, onde o padrão é não rodar
  --uninstall      remove o mindstone instalado nesse prefixo
  -h, --help       esta ajuda

Instala:
  PREFIXO/bin/mindstone
  PREFIXO/share/mindstone/examples/   (jogos de exemplo)
  PREFIXO/share/doc/mindstone/        (README e especificação)
EOF
}

need_value() {
    [[ $# -ge 2 && -n "$2" ]] || { echo "install.sh: $1 precisa de um valor" >&2; exit 2; }
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --prefix) need_value "$@"; DEST="$2"; shift 2 ;;
        --prefix=*) DEST="${1#*=}"; shift ;;
        --version) need_value "$@"; VERSION="$2"; shift 2 ;;
        --version=*) VERSION="${1#*=}"; shift ;;
        --build-dir) need_value "$@"; BUILD_DIR="$2"; shift 2 ;;
        --build-dir=*) BUILD_DIR="${1#*=}"; shift ;;
        --jobs) need_value "$@"; JOBS="$2"; shift 2 ;;
        --jobs=*) JOBS="${1#*=}"; shift ;;
        --from-source) FROM_SOURCE=1; shift ;;
        --binary-only) BINARY_ONLY=1; shift ;;
        --no-tests) RUN_TESTS=0; shift ;;
        --tests) RUN_TESTS=1; shift ;;
        --uninstall) UNINSTALL=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) echo "install.sh: opção desconhecida: $1" >&2; usage >&2; exit 2 ;;
    esac
done

if [[ "$FROM_SOURCE" -eq 1 && "$BINARY_ONLY" -eq 1 ]]; then
    echo "install.sh: --from-source e --binary-only não podem ser usados juntos" >&2
    exit 2
fi

if [[ -z "$DEST" ]]; then
    if [[ "$TERMUX" -eq 1 && -n "${PREFIX:-}" ]]; then DEST="$PREFIX"
    elif [[ "$(id -u)" -eq 0 ]]; then DEST="/usr/local"
    else DEST="$HOME/.local"; fi
fi
# Caminho absoluto, mesmo que a pasta ainda não exista.
case "$DEST" in
    /*) ;;
    *) DEST="$PWD/$DEST" ;;
esac
if [[ -z "$JOBS" ]]; then
    JOBS="$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)"
    # O Android encerra programas que abrem processos demais ou enchem a memória.
    if [[ "$TERMUX" -eq 1 && "$JOBS" -gt 4 ]]; then JOBS=4; fi
fi
if [[ -z "$RUN_TESTS" ]]; then
    if [[ "$TERMUX" -eq 1 ]]; then RUN_TESTS=0; else RUN_TESTS=1; fi
fi

# ----------------------------------------------------------------- saída

if [[ -t 1 ]]; then
    BOLD=$'\033[1m'; GREEN=$'\033[32m'; YELLOW=$'\033[33m'; RED=$'\033[31m'; RESET=$'\033[0m'
else
    BOLD=""; GREEN=""; YELLOW=""; RED=""; RESET=""
fi
step() { echo "${BOLD}==>${RESET} $*"; }
note() { echo "    $*"; }
warn() { echo "${YELLOW}aviso:${RESET} $*" >&2; }
die()  { echo "${RED}erro:${RESET} $*" >&2; exit 1; }

WORK="$(mktemp -d 2>/dev/null || mktemp -d -t mindstone)"
trap 'rm -rf "$WORK"' EXIT

# Usa sudo só quando o prefixo não pode ser escrito pelo usuário atual.
SUDO=""
need_sudo_for() {
    local dir="$1"
    # Sobe até a primeira pasta que já existe.
    while [[ ! -e "$dir" ]]; do dir="$(dirname "$dir")"; done
    if [[ ! -w "$dir" && -z "$SUDO" ]]; then
        command -v sudo >/dev/null 2>&1 || die "sem permissão para escrever em $DEST e o sudo não está disponível. Use --prefix com uma pasta sua, como ~/.local."
        SUDO="sudo"
        step "$DEST precisa de permissão de administrador; o sudo vai pedir sua senha."
    fi
}

# ------------------------------------------------------------- desinstalar

if [[ "$UNINSTALL" -eq 1 ]]; then
    need_sudo_for "$DEST"
    removed=0
    if [[ -e "$DEST/bin/mindstone" ]]; then
        $SUDO rm -f "$DEST/bin/mindstone"
        echo "removido: $DEST/bin/mindstone"
        removed=1
    fi
    for dir in "$DEST/share/mindstone" "$DEST/share/doc/mindstone"; do
        if [[ -d "$dir" ]]; then $SUDO rm -rf "$dir"; echo "removido: $dir"; removed=1; fi
    done
    if [[ "$removed" -eq 0 ]]; then
        echo "nada para remover em $DEST"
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

# --------------------------------------------------------- binário pronto

# Nome do pacote do Release para este sistema, como "linux-x86_64".
platform_name() {
    local os arch
    case "$(uname -s)" in
        Linux) os=linux ;;
        Darwin) os=macos ;;
        *) return 1 ;;
    esac
    case "$(uname -m)" in
        x86_64|amd64) arch=x86_64 ;;
        aarch64|arm64) arch=arm64 ;;
        armv7*|armv8l|armhf) arch=armv7 ;;
        i386|i486|i586|i686) arch=i386 ;;
        riscv64) arch=riscv64 ;;
        ppc64le) arch=ppc64le ;;
        s390x) arch=s390x ;;
        *) return 1 ;;
    esac
    if [[ "$os" == linux ]]; then
        # Kernel de 64 bits com sistema de 32 bits (ex.: Raspberry Pi OS 32 bits).
        if [[ "$(getconf LONG_BIT 2>/dev/null)" == 32 ]]; then
            [[ "$arch" == arm64 ]] && arch=armv7
            [[ "$arch" == x86_64 ]] && arch=i386
        fi
    else
        # Terminal rodando pelo Rosetta num Mac com Apple Silicon.
        if [[ "$arch" == x86_64 && "$(sysctl -n sysctl.proc_translated 2>/dev/null)" == 1 ]]; then
            arch=arm64
        fi
        [[ "$arch" == arm64 || "$arch" == x86_64 ]] || return 1
    fi
    echo "$os-$arch"
}

fetch() {  # URL DESTINO
    if command -v curl >/dev/null 2>&1; then
        curl -fsL --retry 2 --connect-timeout 20 -o "$2" "$1"
    elif command -v wget >/dev/null 2>&1; then
        wget -q -T 20 -O "$2" "$1"
    else
        return 2
    fi
}

sha256_of() {
    if command -v sha256sum >/dev/null 2>&1; then
        sha256sum "$1" | awk '{print $1}'
    elif command -v shasum >/dev/null 2>&1; then
        shasum -a 256 "$1" | awk '{print $1}'
    else
        return 1
    fi
}

INSTALLED_FROM=""

# Retorna 0 se instalou o binário pronto; 1 (com o motivo) se não deu.
try_binary() {
    local platform asset base expected actual version_out
    if [[ "$TERMUX" -eq 1 ]]; then
        note "o Termux roda no Android; os binários prontos são para Linux."
        return 1
    fi
    if ! platform="$(platform_name)"; then
        note "não há binário pronto para $(uname -s) $(uname -m)."
        return 1
    fi
    # Os binários de Linux usam a glibc; sistemas com musl (Alpine) compilam.
    if [[ "$platform" == linux-* ]] && ldd --version 2>&1 | grep -qi musl; then
        note "este sistema usa musl; os binários prontos são para glibc."
        return 1
    fi
    if ! command -v curl >/dev/null 2>&1 && ! command -v wget >/dev/null 2>&1; then
        note "curl ou wget não encontrados para baixar o binário."
        return 1
    fi
    asset="mindstone-$platform.tar.gz"
    if [[ -n "$VERSION" ]]; then
        base="$RELEASES_URL/download/$VERSION"
    else
        base="$RELEASES_URL/latest/download"
    fi
    step "Procurando binário pronto: $asset (${VERSION:-última versão})"
    if ! fetch "$base/$asset" "$WORK/$asset"; then
        note "não há esse binário no Release (ou não foi possível baixá-lo)."
        return 1
    fi
    if ! fetch "$base/SHA256SUMS" "$WORK/SHA256SUMS"; then
        note "o Release não tem SHA256SUMS; sem ele o binário não é usado."
        return 1
    fi
    expected="$(awk -v f="$asset" '$2 == f || $2 == "*" f { print $1 }' "$WORK/SHA256SUMS")"
    if [[ -z "$expected" ]]; then
        note "SHA256SUMS não lista $asset."
        return 1
    fi
    if ! actual="$(sha256_of "$WORK/$asset")"; then
        note "sha256sum/shasum não encontrados para conferir o download."
        return 1
    fi
    if [[ "$actual" != "$expected" ]]; then
        note "o checksum do download não confere."
        return 1
    fi
    mkdir -p "$WORK/pkg"
    if ! tar -xzf "$WORK/$asset" -C "$WORK/pkg" 2>/dev/null || [[ ! -f "$WORK/pkg/bin/mindstone" ]]; then
        note "o pacote baixado está incompleto."
        return 1
    fi
    chmod +x "$WORK/pkg/bin/mindstone"
    # Testa aqui antes de instalar: pega glibc antiga, biblioteca faltando
    # ou arquitetura errada.
    if ! version_out="$("$WORK/pkg/bin/mindstone" --version 2>&1)"; then
        note "o binário pronto não roda neste sistema: $(printf '%s\n' "$version_out" | head -n1)"
        return 1
    fi
    if [[ -f "$WORK/pkg/share/mindstone/examples/snake.ss" ]] &&
        ! "$WORK/pkg/bin/mindstone" --no-storage --frames 30 "$WORK/pkg/share/mindstone/examples/snake.ss" >/dev/null 2>&1; then
        note "o binário pronto falhou no teste rápido."
        return 1
    fi
    need_sudo_for "$DEST"
    step "Instalando $version_out (binário pronto, $platform)"
    # O set -e não vale dentro de uma função chamada como condição, então
    # cada passo importante é conferido.
    if ! $SUDO mkdir -p "$DEST" || ! $SUDO cp -R "$WORK/pkg/." "$DEST/"; then
        note "não foi possível copiar os arquivos para $DEST."
        return 1
    fi
    INSTALLED_FROM="binário pronto para $platform"
    return 0
}

# ------------------------------------------------------------- compilação

# Sugere o comando de instalação de pacotes da distribuição.
package_hint() {
    local what="$1"  # build | readline
    if [[ "$TERMUX" -eq 1 ]]; then
        [[ "$what" == build ]] && echo "pkg install cmake clang make git" || echo "pkg install readline"
    elif command -v apt-get >/dev/null 2>&1; then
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

build_from_source() {
    step "Verificando dependências para compilar"
    local missing=()
    command -v cmake >/dev/null 2>&1 || missing+=("cmake")
    if ! command -v c++ >/dev/null 2>&1 && ! command -v g++ >/dev/null 2>&1 && ! command -v clang++ >/dev/null 2>&1; then
        missing+=("compilador C++17 (g++ ou clang++)")
    fi
    if ! command -v make >/dev/null 2>&1 && ! command -v ninja >/dev/null 2>&1; then
        missing+=("make ou ninja")
    fi
    if [[ -z "$SOURCE_DIR" ]] && ! command -v git >/dev/null 2>&1; then
        missing+=("git (para baixar o código-fonte)")
    fi
    if [[ ${#missing[@]} -gt 0 ]]; then
        echo "${RED}Faltam:${RESET} ${missing[*]}" >&2
        local hint
        hint="$(package_hint build)"
        [[ -n "$hint" ]] && echo "Para instalar: $hint" >&2
        exit 1
    fi

    local cmake_version major minor
    cmake_version="$(cmake --version | head -n1 | grep -oE '[0-9]+\.[0-9]+' | head -n1)"
    if [[ -n "$cmake_version" ]]; then
        major="${cmake_version%%.*}"; minor="${cmake_version#*.}"
        if (( major < 3 || (major == 3 && minor < 16) )); then
            die "é preciso CMake 3.16 ou mais novo (encontrado: $cmake_version)"
        fi
    fi

    # A readline é opcional: sem ela o console funciona, mas sem histórico.
    local have_readline=0 dir
    for dir in /usr/include /usr/local/include /opt/homebrew/include /opt/homebrew/opt/readline/include "${PREFIX:-/usr}/include"; do
        [[ -f "$dir/readline/readline.h" ]] && have_readline=1
    done
    if [[ "$have_readline" -eq 0 ]]; then
        warn "readline não encontrada: o console vai funcionar, mas sem histórico nem edição de linha."
        local hint
        hint="$(package_hint readline)"
        [[ -n "$hint" ]] && echo "       Para ter esses recursos, instale com: $hint e rode este script de novo." >&2
    fi

    if [[ -z "$SOURCE_DIR" ]]; then
        step "Baixando o código-fonte (${VERSION:-branch principal})"
        git clone -q --depth 1 ${VERSION:+--branch "$VERSION"} "$REPO_URL" "$WORK/src" \
            || die "não foi possível baixar o código-fonte de $REPO_URL"
        SOURCE_DIR="$WORK/src"
    fi
    [[ -n "$BUILD_DIR" ]] || BUILD_DIR="$SOURCE_DIR/build-release"

    step "Configurando (prefixo: $DEST)"
    cmake -S "$SOURCE_DIR" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$DEST" >/dev/null

    step "Compilando com $JOBS processo(s)"
    if [[ "$RUN_TESTS" -eq 1 ]]; then
        cmake --build "$BUILD_DIR" -j "$JOBS"
    else
        cmake --build "$BUILD_DIR" -j "$JOBS" --target mindstone
    fi

    if [[ "$RUN_TESTS" -eq 1 ]]; then
        step "Rodando os testes"
        if ! ctest --test-dir "$BUILD_DIR" --output-on-failure; then
            die "os testes falharam; nada foi instalado. Use --no-tests para instalar mesmo assim."
        fi
    fi

    need_sudo_for "$DEST"
    step "Instalando"
    $SUDO cmake --install "$BUILD_DIR" >/dev/null
    INSTALLED_FROM="compilado neste aparelho"
}

# -------------------------------------------------------------- principal

if [[ "$FROM_SOURCE" -eq 0 ]]; then
    if ! try_binary; then
        [[ "$BINARY_ONLY" -eq 1 ]] && die "binário pronto indisponível e --binary-only foi pedido."
        step "Sem binário pronto utilizável; vou compilar a partir do código-fonte."
        build_from_source
    fi
else
    build_from_source
fi

installed="$DEST/bin/mindstone"
"$installed" --version >/dev/null 2>&1 || die "o mindstone foi copiado, mas não executou: $installed"

echo
echo "${GREEN}Pronto!${RESET} $("$installed" --version) instalado em $installed ($INSTALLED_FROM)"
echo "Exemplos em $DEST/share/mindstone/examples"
echo

case ":$PATH:" in
    *":$DEST/bin:"*)
        echo "Experimente:"
        echo "  mindstone                                          # console"
        echo "  mindstone $DEST/share/mindstone/examples/snake.ss   # jogo"
        ;;
    *)
        warn "$DEST/bin não está no seu PATH."
        echo "Para usar só 'mindstone', adicione esta linha ao seu ~/.bashrc (ou ~/.zshrc):"
        echo
        echo "  export PATH=\"$DEST/bin:\$PATH\""
        echo
        echo "Depois abra um novo terminal. Enquanto isso, use o caminho completo:"
        echo "  $installed"
        ;;
esac
