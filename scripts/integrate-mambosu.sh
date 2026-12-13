#!/usr/bin/env bash
# =====================================================================
#  Integración de MamboSU (root) para el kernel Android17 / Miatoll
#  MamboSU = rama xxksu de https://github.com/RapliVx/KernelSU
#
#  Uso:   bash scripts/integrate-mambosu.sh source   -> añade el driver al árbol
#         bash scripts/integrate-mambosu.sh config   -> comprueba out/.config
#  Variables:
#    DEFCONFIG     (solo "source")  defconfig dentro de arch/arm64/configs
#    MAMBOSU_REPO  repo a clonar    (por defecto RapliVx/KernelSU)
#    MAMBOSU_REF   rama, tag o SHA  (por defecto xxksu)
#
#  A diferencia de BakaSU no se parchea fs/exec.c, fs/open.c, fs/stat.c,
#  kernel/sys.c, kernel/reboot.c ni selinuxfs.c: MamboSU se engancha por la
#  tabla de syscalls (CONFIG_KSU_TAMPER_SYSCALL_TABLE) y por kallsyms.
#  BakaSU y MamboSU definen los mismos símbolos (CONFIG_KSU, drivers/kernelsu),
#  por eso una imagen lleva solo uno de los dos.
# =====================================================================
set -euo pipefail

MAMBOSU_REPO="${MAMBOSU_REPO:-https://github.com/RapliVx/KernelSU.git}"
MAMBOSU_REF="${MAMBOSU_REF:-xxksu}"

integrate_source() {
: "${DEFCONFIG:?Falta DEFCONFIG}"

rm -rf KernelSU
git init -q KernelSU
git -C KernelSU remote add origin "$MAMBOSU_REPO"
git -C KernelSU fetch -q --depth=1 origin "$MAMBOSU_REF"
git -C KernelSU checkout -q FETCH_HEAD
MAMBOSU_SHA="$(git -C KernelSU rev-parse HEAD)"
echo "MamboSU: $MAMBOSU_REPO @ $MAMBOSU_REF ($MAMBOSU_SHA)"
if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
    echo "- MamboSU: \`$MAMBOSU_REF\` @ \`${MAMBOSU_SHA:0:12}\`" >> "$GITHUB_STEP_SUMMARY"
fi

KSU_KERNEL_DIR=KernelSU/kernel
for f in Kconfig Makefile ksu.c; do
    [ -f "$KSU_KERNEL_DIR/$f" ] || { echo "::error::MamboSU: falta $KSU_KERNEL_DIR/$f (¿cambió la estructura del repo?)"; exit 1; }
done
grep -q 'KSU_TAMPER_SYSCALL_TABLE' "$KSU_KERNEL_DIR/Kconfig" \
    || { echo "::error::MamboSU: este ref no tiene CONFIG_KSU_TAMPER_SYSCALL_TABLE (hace falta para el modo sin hooks)"; exit 1; }

ln -sfn "../$KSU_KERNEL_DIR" drivers/kernelsu
grep -q 'CONFIG_KSU) += kernelsu/' drivers/Makefile || echo 'obj-$(CONFIG_KSU) += kernelsu/' >> drivers/Makefile
grep -q 'source "drivers/kernelsu/Kconfig"' drivers/Kconfig || sed -i '/^endmenu/i source "drivers/kernelsu/Kconfig"' drivers/Kconfig

CFG="arch/arm64/configs/$DEFCONFIG"
test -f "$CFG"
for opt in CONFIG_KALLSYMS=y CONFIG_KSU=y CONFIG_KSU_TAMPER_SYSCALL_TABLE=y; do
    grep -q "^$opt\$" "$CFG" || echo "$opt" >> "$CFG"
done
}

check_config() {
# Se ejecuta después de "make olddefconfig": un símbolo con dependencias sin
# cumplir desaparece en silencio, así que aquí se comprueba que sigue activo.
test -f out/.config || { echo "::error::out/.config no existe"; exit 1; }
local missing=0 opt
for opt in CONFIG_KSU=y CONFIG_KSU_TAMPER_SYSCALL_TABLE=y CONFIG_KALLSYMS=y CONFIG_SECURITY_SELINUX=y; do
    if ! grep -q "^$opt\$" out/.config; then
        echo "::error::MamboSU: $opt no está en out/.config"
        missing=1
    fi
done
[ "$missing" -eq 0 ] || exit 1
echo "MamboSU: opciones KSU verificadas en out/.config"
}

case "${1:-source}" in
  source) integrate_source ;;
  config) check_config ;;
  *) echo "Uso: $0 [source|config]" >&2; exit 2 ;;
esac
