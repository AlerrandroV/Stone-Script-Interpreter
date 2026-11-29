#!/usr/bin/env bash
# Creates the release signing key for the MindStone app. Run it ONCE, on your
# own computer, then store the key in the repository's GitHub Secrets.
#
# Every release must be signed with this same key, or Android refuses to
# update the app over an installed copy. Keep a backup of the .jks file and
# its password somewhere safe: if they are lost, users have to uninstall the
# app to install new versions.
#
#   android/tools/create-release-key.sh [output.jks]

set -euo pipefail

OUT="${1:-mindstone-release.jks}"
ALIAS="mindstone"

die() { echo "erro: $*" >&2; exit 1; }

command -v keytool >/dev/null 2>&1 || die "keytool não encontrado; instale um JDK (17 ou mais novo)."
[[ -e "$OUT" ]] && die "$OUT já existe. Não gere outra chave se já tem uma: use a que existe."

out_dir="$(cd "$(dirname "$OUT")" && pwd)"
if git -C "$out_dir" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
    echo "aviso: $out_dir está dentro de um repositório git."
    echo "       Guarde a chave fora de qualquer repositório (ex.: ~/chaves/mindstone-release.jks)."
    read -rp "Continuar mesmo assim? [s/N] " answer
    [[ "$answer" == "s" || "$answer" == "S" ]] || exit 1
fi

read -rsp "Senha da chave (mínimo 8 caracteres): " MINDSTONE_PASS; echo
[[ ${#MINDSTONE_PASS} -ge 8 ]] || die "a senha precisa ter pelo menos 8 caracteres."
read -rsp "Repita a senha: " again; echo
[[ "$MINDSTONE_PASS" == "$again" ]] || die "as senhas não conferem."
read -rp "Nome no certificado [MindStone]: " cn
cn="${cn:-MindStone}"
export MINDSTONE_PASS

# PKCS12 keystore, RSA 4096, valid for 100 years. The password goes through
# the environment so it does not show up in the process list.
keytool -genkeypair -v \
    -keystore "$OUT" -storetype PKCS12 \
    -alias "$ALIAS" -keyalg RSA -keysize 4096 -validity 36500 \
    -dname "CN=$cn" \
    -storepass:env MINDSTONE_PASS -keypass:env MINDSTONE_PASS >/dev/null

base64 < "$OUT" | tr -d '\n' > "$OUT.base64.txt"
fingerprint="$(keytool -list -v -keystore "$OUT" -storepass:env MINDSTONE_PASS -alias "$ALIAS" \
    | grep -i 'SHA256:' | head -n1 | sed 's/.*SHA256: *//')"

cat <<MSG

Chave criada: $OUT
Impressão digital SHA-256 do certificado:
  $fingerprint

Agora cadastre dois secrets no GitHub, em
  Settings > Secrets and variables > Actions > New repository secret

  MINDSTONE_KEYSTORE_BASE64    o conteúdo de $OUT.base64.txt
  MINDSTONE_KEYSTORE_PASSWORD  a senha que você acabou de digitar

Com o GitHub CLI, dá para fazer pelo terminal:
  gh secret set MINDSTONE_KEYSTORE_BASE64 < "$OUT.base64.txt"
  gh secret set MINDSTONE_KEYSTORE_PASSWORD

Depois:
  1. Apague $OUT.base64.txt (ele é só uma cópia da chave).
  2. Faça backup de $OUT e da senha em um lugar seguro.
  3. Cada build do CI mostra a impressão digital acima; ela deve ser sempre a mesma.
MSG
