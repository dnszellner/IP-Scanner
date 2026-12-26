#!/usr/bin/env bash
set -euo pipefail

if [ "$#" -lt 3 ]; then
    echo "Usage: $0 <binary_path> <source_dir> <build_dir>"
    exit 1
fi

BIN_PATH="$(realpath "$1")"
SRC_DIR="$(realpath "$2")"
BUILD_DIR="$(realpath "$3")"

ARCH="$(uname -m)"
APP_ID="org.openipscanner.OpenIPScanner"
RELEASE_DIR="${SRC_DIR}/release"
OUTPUT_FLATPAK="${RELEASE_DIR}/OpenIPScanner-${ARCH}.flatpak"

if ! command -v flatpak >/dev/null 2>&1; then
    echo "==> Warning: 'flatpak' command not found; skipping Flatpak bundle generation."
    exit 0
fi

mkdir -p "${RELEASE_DIR}"

# Build in a native POSIX temporary directory so OSTree hardlinks/xattrs work on any filesystem (including WSL /mnt/c)
WORK_DIR="$(mktemp -d "${TMPDIR:-/tmp}/openipscanner-flatpak.XXXXXXXXXX")"
trap 'rm -rf "${WORK_DIR}"' EXIT

FP_BUILD_DIR="${WORK_DIR}/build"
FP_REPO_DIR="${WORK_DIR}/repo"
FP_BUNDLE_TMP="${WORK_DIR}/OpenIPScanner-${ARCH}.flatpak"

echo "==> Preparing Flatpak build tree..."
mkdir -p "${FP_BUILD_DIR}/files/bin" \
         "${FP_BUILD_DIR}/files/lib" \
         "${FP_BUILD_DIR}/files/plugins" \
         "${FP_BUILD_DIR}/files/share/applications" \
         "${FP_BUILD_DIR}/files/share/metainfo" \
         "${FP_BUILD_DIR}/files/share/knotifications6" \
         "${FP_BUILD_DIR}/files/share/icons/hicolor/scalable/apps" \
         "${FP_BUILD_DIR}/files/share/icons/hicolor/256x256/apps" \
         "${FP_BUILD_DIR}/files/share/licenses/openipscanner" \
         "${FP_BUILD_DIR}/export/share/applications" \
         "${FP_BUILD_DIR}/export/share/metainfo" \
         "${FP_BUILD_DIR}/export/share/icons/hicolor/scalable/apps" \
         "${FP_BUILD_DIR}/export/share/icons/hicolor/256x256/apps"

# Copy binary and create wrapper that configures bundled Qt libs & plugins
cp -f "${BIN_PATH}" "${FP_BUILD_DIR}/files/bin/openipscanner.bin"
chmod 0755 "${FP_BUILD_DIR}/files/bin/openipscanner.bin"

cat > "${FP_BUILD_DIR}/files/bin/openipscanner" << 'EOF'
#!/usr/bin/env bash
# Preserve the environment before prepending Flatpak runtime paths
export OIS_BUNDLE_DIR="/app"
export OIS_ENV_SAVED=1
if [ "${PATH+x}" = "x" ]; then export OIS_ORIG_PATH="${PATH}"; fi
if [ "${XDG_DATA_DIRS+x}" = "x" ]; then export OIS_ORIG_XDG_DATA_DIRS="${XDG_DATA_DIRS}"; fi
if [ "${LD_LIBRARY_PATH+x}" = "x" ]; then export OIS_ORIG_LD_LIBRARY_PATH="${LD_LIBRARY_PATH}"; fi
if [ "${QT_PLUGIN_PATH+x}" = "x" ]; then export OIS_ORIG_QT_PLUGIN_PATH="${QT_PLUGIN_PATH}"; fi
if [ "${QT_QPA_PLATFORM_PLUGIN_PATH+x}" = "x" ]; then export OIS_ORIG_QT_QPA_PLATFORM_PLUGIN_PATH="${QT_QPA_PLATFORM_PLUGIN_PATH}"; fi
if [ "${QT_QPA_PLATFORM+x}" = "x" ]; then export OIS_ORIG_QT_QPA_PLATFORM="${QT_QPA_PLATFORM}"; fi
export LD_LIBRARY_PATH="/app/lib${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"
export QT_PLUGIN_PATH="/app/plugins"
export QT_QPA_PLATFORM_PLUGIN_PATH="/app/plugins/platforms"
export QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1
# Under WSLg, Weston's Wayland compositor does not provide server-side window decorations;
# XWayland (xcb) integrates with WSLg's window manager to provide native Windows title bars.
if [ -z "${QT_QPA_PLATFORM:-}" ] && [ -n "${DISPLAY:-}" ] && { [ -n "${WSL_DISTRO_NAME:-}" ] || [ -n "${WSL_INTEROP:-}" ] || [ -d "/mnt/wslg" ]; }; then
    export QT_QPA_PLATFORM=xcb
fi
exec -a openipscanner "/app/bin/openipscanner.bin" "$@"
EOF
chmod 0755 "${FP_BUILD_DIR}/files/bin/openipscanner"

# Reuse bundled Qt libraries and plugins from AppDir if available, otherwise collect directly
APPDIR="${BUILD_DIR}/AppDir"
if [ -d "${APPDIR}/usr/lib" ] && [ -d "${APPDIR}/usr/plugins" ]; then
    cp -a "${APPDIR}/usr/lib/." "${FP_BUILD_DIR}/files/lib/"
    cp -a "${APPDIR}/usr/plugins/." "${FP_BUILD_DIR}/files/plugins/"
else
    echo "==> AppDir not present; bundling Qt plugins and shared libraries directly for Flatpak..."
    QT_PLUGINS_DIR=""
    for cmd in "qmake6 -query QT_INSTALL_PLUGINS" \
               "qtpaths6 --plugin-dir" \
               "qmake -query QT_INSTALL_PLUGINS" \
               "qtpaths --plugin-dir"; do
        bin_name="${cmd%% *}"
        if command -v "${bin_name}" >/dev/null 2>&1; then
            candidate="$(${cmd} 2>/dev/null || true)"
            if [ -n "${candidate}" ] && [ -d "${candidate}" ]; then
                QT_PLUGINS_DIR="${candidate}"
                break
            fi
        fi
    done

    if [ -z "${QT_PLUGINS_DIR}" ]; then
        QT_CORE_LIB="$(ldd "${FP_BUILD_DIR}/files/bin/openipscanner.bin" | awk '/libQt[56]Core\.so/ {print $3; exit}')"
        if [ -n "${QT_CORE_LIB}" ]; then
            QT_LIB_DIR="$(dirname "$(realpath "${QT_CORE_LIB}")")"
            for cand in "${QT_LIB_DIR}/qt6/plugins" "${QT_LIB_DIR}/qt5/plugins" "${QT_LIB_DIR}/../plugins"; do
                if [ -d "${cand}" ]; then
                    QT_PLUGINS_DIR="$(realpath "${cand}")"
                    break
                fi
            done
        fi
    fi

    if [ -n "${QT_PLUGINS_DIR}" ] && [ -d "${QT_PLUGINS_DIR}" ]; then
        for subdir in platforms wayland-shell-integration wayland-decoration-client \
                      wayland-graphics-integration-client egldeviceintegrations \
                      xcbglintegrations styles iconengines imageformats tls networkinformation \
                      platformthemes; do
            if [ -d "${QT_PLUGINS_DIR}/${subdir}" ]; then
                cp -rL "${QT_PLUGINS_DIR}/${subdir}" "${FP_BUILD_DIR}/files/plugins/"
            fi
        done
    fi

    is_excluded_lib() {
        local base
        base="$(basename "$1")"
        case "${base}" in
            ld-linux*.so*|libc.so*|libm.so*|libdl.so*|librt.so*|libpthread.so*|libresolv.so*|\
            libnsl.so*|libutil.so*|libcrypt.so*|libgcc_s.so*|libstdc++.so*|\
            libGL.so*|libGLX.so*|libOpenGL.so*|libGLdispatch.so*|libEGL.so*|libgbm.so*|libdrm*.so*|\
            libX11.so*|libxcb.so*|libasound.so*|libfontconfig.so*|libfreetype.so*|libharfbuzz.so*|\
            libdbus-1.so*|libsystemd.so*|libudev.so*|libz.so*|libexpat.so*)
                return 0
                ;;
            *)
                return 1
                ;;
        esac
    }

    collect_deps() {
        local target="$1"
        ldd "${target}" 2>/dev/null | awk '/=> \// {print $3}' | while read -r libpath; do
            [ -z "${libpath}" ] && continue
            [ ! -f "${libpath}" ] && continue
            if ! is_excluded_lib "${libpath}"; then
                local libname
                libname="$(basename "${libpath}")"
                if [ ! -f "${FP_BUILD_DIR}/files/lib/${libname}" ]; then
                    cp -L "${libpath}" "${FP_BUILD_DIR}/files/lib/${libname}"
                    chmod 0755 "${FP_BUILD_DIR}/files/lib/${libname}" || true
                fi
            fi
        done
    }

    collect_deps "${FP_BUILD_DIR}/files/bin/openipscanner.bin"
    find "${FP_BUILD_DIR}/files/plugins" -type f -name "*.so*" | while read -r plugin; do
        collect_deps "${plugin}"
    done
    find "${FP_BUILD_DIR}/files/lib" -type f -name "*.so*" | while read -r bundled_lib; do
        collect_deps "${bundled_lib}"
    done

    if command -v dpkg >/dev/null 2>&1; then
        mkdir -p "${FP_BUILD_DIR}/files/share/licenses/bundled-libs"
        find "${FP_BUILD_DIR}/files/lib" -maxdepth 1 -type f -name "*.so*" | while read -r bundled_lib; do
            libname="$(basename "${bundled_lib}")"
            pkg_list="$(dpkg -S "*/${libname}" 2>/dev/null | awk -F: '{print $1}' | sort -u || true)"
            for pkg in ${pkg_list}; do
                [ -z "${pkg}" ] && continue
                if [ -f "/usr/share/doc/${pkg}/copyright" ] && [ ! -f "${FP_BUILD_DIR}/files/share/licenses/bundled-libs/${pkg}.copyright" ]; then
                    cp -f "/usr/share/doc/${pkg}/copyright" "${FP_BUILD_DIR}/files/share/licenses/bundled-libs/${pkg}.copyright"
                fi
            done
        done
    fi
fi

# Copy licenses, desktop entry, metainfo, and icons into both /app/share and export/share
cp -f "${SRC_DIR}/LICENSE" "${FP_BUILD_DIR}/files/share/licenses/openipscanner/LICENSE"
cp -f "${SRC_DIR}/THIRD_PARTY_NOTICES.md" "${FP_BUILD_DIR}/files/share/licenses/openipscanner/THIRD_PARTY_NOTICES.md"
cp -f "${SRC_DIR}/packaging/linux/openipscanner.notifyrc" \
      "${FP_BUILD_DIR}/files/share/knotifications6/openipscanner.notifyrc"
if [ -d "${APPDIR}/usr/share/licenses/bundled-libs" ]; then
    mkdir -p "${FP_BUILD_DIR}/files/share/licenses/bundled-libs"
    cp -a "${APPDIR}/usr/share/licenses/bundled-libs/." "${FP_BUILD_DIR}/files/share/licenses/bundled-libs/"
fi

for target_share in "${FP_BUILD_DIR}/files/share" "${FP_BUILD_DIR}/export/share"; do
    cp -f "${SRC_DIR}/packaging/linux/${APP_ID}.desktop" \
          "${target_share}/applications/${APP_ID}.desktop"
    cp -f "${SRC_DIR}/packaging/linux/${APP_ID}.metainfo.xml" \
          "${target_share}/metainfo/${APP_ID}.metainfo.xml"
    cp -f "${SRC_DIR}/packaging/icons/openipscanner.svg" \
          "${target_share}/icons/hicolor/scalable/apps/${APP_ID}.svg"
    cp -f "${SRC_DIR}/packaging/icons/openipscanner.png" \
          "${target_share}/icons/hicolor/256x256/apps/${APP_ID}.png"
done

# Detect an installed freedesktop/KDE runtime version if present, otherwise default to 25.08
RUNTIME_REF="org.freedesktop.Platform/${ARCH}/25.08"
SDK_REF="org.freedesktop.Sdk/${ARCH}/25.08"
if flatpak list --runtime --columns=application,arch,branch 2>/dev/null | grep -q "^org\.kde\.Platform"; then
    KDE_BRANCH="$(flatpak list --runtime --columns=application,branch 2>/dev/null | awk '$1 == "org.kde.Platform" {print $2; exit}')"
    if [ -n "${KDE_BRANCH}" ]; then
        RUNTIME_REF="org.kde.Platform/${ARCH}/${KDE_BRANCH}"
        SDK_REF="org.kde.Sdk/${ARCH}/${KDE_BRANCH}"
    fi
elif flatpak list --runtime --columns=application,arch,branch 2>/dev/null | grep -q "^org\.freedesktop\.Platform"; then
    FD_BRANCH="$(flatpak list --runtime --columns=application,branch 2>/dev/null | awk '$1 == "org.freedesktop.Platform" {print $2; exit}')"
    if [ -n "${FD_BRANCH}" ]; then
        RUNTIME_REF="org.freedesktop.Platform/${ARCH}/${FD_BRANCH}"
        SDK_REF="org.freedesktop.Sdk/${ARCH}/${FD_BRANCH}"
    fi
fi

cat > "${FP_BUILD_DIR}/metadata" << EOF
[Application]
name=${APP_ID}
runtime=${RUNTIME_REF}
sdk=${SDK_REF}
command=openipscanner

[Context]
shared=network;ipc;
sockets=x11;wayland;
devices=dri;
filesystems=host;xdg-config/kdeglobals:ro;

[Session Bus Policy]
org.freedesktop.Flatpak=talk
org.freedesktop.portal.Desktop=talk
com.canonical.AppMenu.Registrar=talk
EOF

echo "==> Exporting Flatpak OSTree repository..."
flatpak build-export --arch="${ARCH}" --disable-sandbox "${FP_REPO_DIR}" "${FP_BUILD_DIR}" stable

echo "==> Building single-file Flatpak bundle ${OUTPUT_FLATPAK}..."
flatpak build-bundle --arch="${ARCH}" \
    --runtime-repo=https://flathub.org/repo/flathub.flatpakrepo \
    "${FP_REPO_DIR}" "${FP_BUNDLE_TMP}" "${APP_ID}" stable

rm -f "${OUTPUT_FLATPAK}" "${SRC_DIR}/OpenIPScanner-${ARCH}.flatpak"
cp -f "${FP_BUNDLE_TMP}" "${OUTPUT_FLATPAK}"
echo "==> Successfully created Flatpak bundle: ${OUTPUT_FLATPAK}"
