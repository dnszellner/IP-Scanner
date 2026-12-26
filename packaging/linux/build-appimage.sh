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
APPDIR="${BUILD_DIR}/AppDir"
OUTPUT_APPIMAGE="${BUILD_DIR}/OpenIPScanner-${ARCH}.AppImage"
CACHE_DIR="${BUILD_DIR}/.appimage-cache"

echo "==> Preparing AppDir at ${APPDIR}..."
rm -rf "${APPDIR}"
mkdir -p "${APPDIR}/usr/bin" \
         "${APPDIR}/usr/lib" \
         "${APPDIR}/usr/plugins" \
         "${APPDIR}/usr/share/applications" \
         "${APPDIR}/usr/share/metainfo" \
         "${APPDIR}/usr/share/knotifications6" \
         "${APPDIR}/usr/share/icons/hicolor/scalable/apps" \
         "${APPDIR}/usr/share/icons/hicolor/256x256/apps" \
         "${APPDIR}/usr/share/licenses/openipscanner" \
         "${APPDIR}/usr/share/doc/openipscanner"

cp -f "${BIN_PATH}" "${APPDIR}/usr/bin/openipscanner"
chmod +x "${APPDIR}/usr/bin/openipscanner"

cp -f "${SRC_DIR}/LICENSE" "${APPDIR}/usr/share/licenses/openipscanner/LICENSE"
cp -f "${SRC_DIR}/THIRD_PARTY_NOTICES.md" "${APPDIR}/usr/share/licenses/openipscanner/THIRD_PARTY_NOTICES.md"
cp -f "${SRC_DIR}/LICENSE" "${APPDIR}/usr/share/doc/openipscanner/LICENSE"
cp -f "${SRC_DIR}/THIRD_PARTY_NOTICES.md" "${APPDIR}/usr/share/doc/openipscanner/THIRD_PARTY_NOTICES.md"

cp -f "${SRC_DIR}/packaging/linux/org.openipscanner.OpenIPScanner.desktop" \
      "${APPDIR}/usr/share/applications/org.openipscanner.OpenIPScanner.desktop"
cp -f "${SRC_DIR}/packaging/linux/org.openipscanner.OpenIPScanner.desktop" \
      "${APPDIR}/org.openipscanner.OpenIPScanner.desktop"

cp -f "${SRC_DIR}/packaging/linux/org.openipscanner.OpenIPScanner.metainfo.xml" \
      "${APPDIR}/usr/share/metainfo/org.openipscanner.OpenIPScanner.metainfo.xml"

cp -f "${SRC_DIR}/packaging/linux/openipscanner.notifyrc" \
      "${APPDIR}/usr/share/knotifications6/openipscanner.notifyrc"

cp -f "${SRC_DIR}/packaging/icons/openipscanner.svg" \
      "${APPDIR}/usr/share/icons/hicolor/scalable/apps/org.openipscanner.OpenIPScanner.svg"
cp -f "${SRC_DIR}/packaging/icons/openipscanner.svg" \
      "${APPDIR}/org.openipscanner.OpenIPScanner.svg"

cp -f "${SRC_DIR}/packaging/icons/openipscanner.png" \
      "${APPDIR}/usr/share/icons/hicolor/256x256/apps/org.openipscanner.OpenIPScanner.png"
cp -f "${SRC_DIR}/packaging/icons/openipscanner.png" \
      "${APPDIR}/org.openipscanner.OpenIPScanner.png"
cp -f "${SRC_DIR}/packaging/icons/openipscanner.png" \
      "${APPDIR}/.DirIcon"

cat > "${APPDIR}/AppRun" << 'EOF'
#!/usr/bin/env bash
HERE="$(dirname "$(readlink -f "${0}")")"
# Preserve the host environment before prepending bundle paths so launched host apps stay clean
export OIS_BUNDLE_DIR="${HERE}"
export OIS_ENV_SAVED=1
if [ "${PATH+x}" = "x" ]; then export OIS_ORIG_PATH="${PATH}"; fi
if [ "${LD_LIBRARY_PATH+x}" = "x" ]; then export OIS_ORIG_LD_LIBRARY_PATH="${LD_LIBRARY_PATH}"; fi
if [ "${QT_PLUGIN_PATH+x}" = "x" ]; then export OIS_ORIG_QT_PLUGIN_PATH="${QT_PLUGIN_PATH}"; fi
if [ "${QT_QPA_PLATFORM_PLUGIN_PATH+x}" = "x" ]; then export OIS_ORIG_QT_QPA_PLATFORM_PLUGIN_PATH="${QT_QPA_PLATFORM_PLUGIN_PATH}"; fi
if [ "${XDG_DATA_DIRS+x}" = "x" ]; then export OIS_ORIG_XDG_DATA_DIRS="${XDG_DATA_DIRS}"; fi
if [ "${QT_QPA_PLATFORM+x}" = "x" ]; then export OIS_ORIG_QT_QPA_PLATFORM="${QT_QPA_PLATFORM}"; fi
export PATH="${HERE}/usr/bin:${PATH}"
export LD_LIBRARY_PATH="${HERE}/usr/lib:${LD_LIBRARY_PATH:-}"
export QT_PLUGIN_PATH="${HERE}/usr/plugins"
export QT_QPA_PLATFORM_PLUGIN_PATH="${HERE}/usr/plugins/platforms"
export QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1
export XDG_DATA_DIRS="${HERE}/usr/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}"
# Under WSLg, Weston's Wayland compositor does not provide server-side window decorations;
# XWayland (xcb) integrates with WSLg's window manager to provide native Windows title bars.
if [ -z "${QT_QPA_PLATFORM:-}" ] && [ -n "${DISPLAY:-}" ] && { [ -n "${WSL_DISTRO_NAME:-}" ] || [ -n "${WSL_INTEROP:-}" ] || [ -d "/mnt/wslg" ]; }; then
    export QT_QPA_PLATFORM=xcb
fi
exec "${HERE}/usr/bin/openipscanner" "$@"
EOF
chmod +x "${APPDIR}/AppRun"

# Detect Qt plugins directory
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
    QT_CORE_LIB="$(ldd "${APPDIR}/usr/bin/openipscanner" | awk '/libQt[56]Core\.so/ {print $3; exit}')"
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
    echo "==> Bundling Qt plugins from ${QT_PLUGINS_DIR}..."
    for subdir in platforms wayland-shell-integration wayland-decoration-client \
                  wayland-graphics-integration-client egldeviceintegrations \
                  xcbglintegrations styles iconengines imageformats tls networkinformation \
                  platformthemes; do
        if [ -d "${QT_PLUGINS_DIR}/${subdir}" ]; then
            cp -rL "${QT_PLUGINS_DIR}/${subdir}" "${APPDIR}/usr/plugins/"
        fi
    done
fi

# Bundle shared libraries needed by the executable and Qt plugins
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

echo "==> Resolving and bundling shared libraries..."
collect_deps() {
    local target="$1"
    ldd "${target}" 2>/dev/null | awk '/=> \// {print $3}' | while read -r libpath; do
        [ -z "${libpath}" ] && continue
        [ ! -f "${libpath}" ] && continue
        if ! is_excluded_lib "${libpath}"; then
            local libname
            libname="$(basename "${libpath}")"
            if [ ! -f "${APPDIR}/usr/lib/${libname}" ]; then
                cp -L "${libpath}" "${APPDIR}/usr/lib/${libname}"
                chmod 0755 "${APPDIR}/usr/lib/${libname}" || true
            fi
        fi
    done
}

collect_deps "${APPDIR}/usr/bin/openipscanner"
find "${APPDIR}/usr/plugins" -type f -name "*.so*" | while read -r plugin; do
    collect_deps "${plugin}"
done
# Second pass for transitive dependencies of bundled libraries
find "${APPDIR}/usr/lib" -type f -name "*.so*" | while read -r bundled_lib; do
    collect_deps "${bundled_lib}"
done

# Bundle upstream copyright files for system shared libraries (Debian/Ubuntu)
if command -v dpkg >/dev/null 2>&1; then
    mkdir -p "${APPDIR}/usr/share/licenses/bundled-libs"
    find "${APPDIR}/usr/lib" -maxdepth 1 -type f -name "*.so*" | while read -r bundled_lib; do
        libname="$(basename "${bundled_lib}")"
        pkg_list="$(dpkg -S "*/${libname}" 2>/dev/null | awk -F: '{print $1}' | sort -u || true)"
        for pkg in ${pkg_list}; do
            [ -z "${pkg}" ] && continue
            if [ -f "/usr/share/doc/${pkg}/copyright" ] && [ ! -f "${APPDIR}/usr/share/licenses/bundled-libs/${pkg}.copyright" ]; then
                cp -f "/usr/share/doc/${pkg}/copyright" "${APPDIR}/usr/share/licenses/bundled-libs/${pkg}.copyright"
            fi
        done
    done
fi

# Locate or download pinned appimagetool with SHA-256 verification
APPIMAGETOOL=""
APPIMAGETOOL_TAG="1.9.1"
EXPECTED_SHA256=""
case "${ARCH}" in
    x86_64)  EXPECTED_SHA256="ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0" ;;
    aarch64) EXPECTED_SHA256="f0837e7448a0c1e4e650a93bb3e85802546e60654ef287576f46c71c126a9158" ;;
esac

verify_appimagetool_sha256() {
    local file="$1"
    if [ -z "${EXPECTED_SHA256}" ]; then
        return 1
    fi
    local actual=""
    if command -v sha256sum >/dev/null 2>&1; then
        actual="$(sha256sum "${file}" | awk '{print $1}')"
    elif command -v shasum >/dev/null 2>&1; then
        actual="$(shasum -a 256 "${file}" | awk '{print $1}')"
    else
        return 1
    fi
    [ "${actual}" = "${EXPECTED_SHA256}" ]
}

if command -v appimagetool >/dev/null 2>&1; then
    APPIMAGETOOL="$(command -v appimagetool)"
elif [ -n "${EXPECTED_SHA256}" ]; then
    mkdir -p "${CACHE_DIR}"
    CACHED_TOOL="${CACHE_DIR}/appimagetool-${APPIMAGETOOL_TAG}-${ARCH}.AppImage"
    if [ -f "${CACHED_TOOL}" ] && ! verify_appimagetool_sha256 "${CACHED_TOOL}"; then
        rm -f "${CACHED_TOOL}"
    fi
    if [ ! -x "${CACHED_TOOL}" ]; then
        URL="https://github.com/AppImage/appimagetool/releases/download/${APPIMAGETOOL_TAG}/appimagetool-${ARCH}.AppImage"
        echo "==> Downloading appimagetool ${APPIMAGETOOL_TAG} from ${URL}..."
        if command -v curl >/dev/null 2>&1; then
            curl -fsSL -o "${CACHED_TOOL}" "${URL}" || rm -f "${CACHED_TOOL}"
        elif command -v wget >/dev/null 2>&1; then
            wget -q -O "${CACHED_TOOL}" "${URL}" || rm -f "${CACHED_TOOL}"
        fi
        if [ -f "${CACHED_TOOL}" ]; then
            if verify_appimagetool_sha256 "${CACHED_TOOL}"; then
                chmod +x "${CACHED_TOOL}"
            else
                echo "==> Warning: appimagetool SHA-256 verification failed; discarding downloaded binary."
                rm -f "${CACHED_TOOL}"
            fi
        fi
    fi
    if [ -x "${CACHED_TOOL}" ]; then
        APPIMAGETOOL="${CACHED_TOOL}"
    fi
fi

rm -f "${OUTPUT_APPIMAGE}"

RELEASE_DIR="${SRC_DIR}/release"
mkdir -p "${RELEASE_DIR}"
cp -f "${BIN_PATH}" "${RELEASE_DIR}/openipscanner"
chmod +x "${RELEASE_DIR}/openipscanner"

if [ -n "${APPIMAGETOOL}" ]; then
    echo "==> Building ${OUTPUT_APPIMAGE} with appimagetool..."
    ARCH="${ARCH}" APPIMAGE_EXTRACT_AND_RUN=1 "${APPIMAGETOOL}" --no-appstream "${APPDIR}" "${OUTPUT_APPIMAGE}"
    chmod +x "${OUTPUT_APPIMAGE}"
    cp -f "${OUTPUT_APPIMAGE}" "${RELEASE_DIR}/OpenIPScanner-${ARCH}.AppImage"
    chmod +x "${RELEASE_DIR}/OpenIPScanner-${ARCH}.AppImage"
    rm -f "${OUTPUT_APPIMAGE}"
    echo "==> Successfully created standalone AppImage: ${RELEASE_DIR}/OpenIPScanner-${ARCH}.AppImage"
else
    echo "==> appimagetool unavailable (offline); creating self-extracting standalone AppImage archive..."
    cat > "${OUTPUT_APPIMAGE}" << 'STUB_EOF'
#!/usr/bin/env bash
set -euo pipefail
SELF="$(readlink -f "$0")"
ARCHIVE_LINE="$(awk '/^__APPIMAGE_PAYLOAD_BELOW__$/ {print NR + 1; exit 0; }' "${SELF}")"
if [ "${1:-}" = "--appimage-extract" ]; then
    mkdir -p squashfs-root
    tail -n "+${ARCHIVE_LINE}" "${SELF}" | tar -xzf - -C squashfs-root
    echo "Extracted AppImage contents to squashfs-root/"
    exit 0
fi
EXTRACT_DIR="$(mktemp -d "${TMPDIR:-/tmp}/openipscanner-appimage.XXXXXXXXXX")"
chmod 0700 "${EXTRACT_DIR}"
trap 'rm -rf "${EXTRACT_DIR}"' EXIT
tail -n "+${ARCHIVE_LINE}" "${SELF}" | tar -xzf - -C "${EXTRACT_DIR}"
exec "${EXTRACT_DIR}/AppRun" "$@"
__APPIMAGE_PAYLOAD_BELOW__
STUB_EOF
    tar -czf - -C "${APPDIR}" . >> "${OUTPUT_APPIMAGE}"
    chmod +x "${OUTPUT_APPIMAGE}"
    cp -f "${OUTPUT_APPIMAGE}" "${RELEASE_DIR}/OpenIPScanner-${ARCH}.AppImage"
    chmod +x "${RELEASE_DIR}/OpenIPScanner-${ARCH}.AppImage"
    rm -f "${OUTPUT_APPIMAGE}"
    echo "==> Successfully created standalone self-extracting AppImage: ${RELEASE_DIR}/OpenIPScanner-${ARCH}.AppImage"
fi

# Clean up any legacy artifact from the project root
rm -f "${SRC_DIR}/OpenIPScanner-${ARCH}.AppImage"
