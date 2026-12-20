#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(cat VERSION)
case $(uname -m) in
  x86_64) cpu=x64; deb=amd64; hash=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d;;
  aarch64) cpu=arm64; deb=arm64; hash=00cbdfcf917cc6c0ff6d3347d59e0ca1f7f45a6df1a428a0d6d8a78664d87444;;
  *) exit 2;;
esac
out="$PWD/dist/Glimlow-linux-$cpu"
mkdir -p dist
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
root="$work/root"
DESTDIR="$root" cmake --install build-linux --prefix /usr
if [[ ${1:-} == --rpm ]]; then
cat > "$work/glimlow.spec" <<END
Name: glimlow
Version: $version
Release: 1
Summary: Evolving mathematical artwork and screen saver
License: MIT
Requires: gtk4 >= 4.8
Requires: pulseaudio-libs
%description
Glimlow native desktop application and screen saver.
%install
mkdir -p %{buildroot}
cp -a $root/usr %{buildroot}/
%files
/usr/bin/glimlow
/usr/share/applications/glimlow.desktop
/usr/share/icons/hicolor/256x256/apps/glimlow.png
/usr/share/doc/glimlow/LICENSE
END
rpmbuild -bb --define "_topdir $work/rpm" --define 'debug_package %{nil}' "$work/glimlow.spec"
cp "$work"/rpm/RPMS/*/glimlow-*.rpm "$out.rpm"
exit 0
fi
mkdir "$root/DEBIAN"
cat > "$root/DEBIAN/control" <<END
Package: glimlow
Version: $version
Section: graphics
Priority: optional
Architecture: $deb
Maintainer: Emmett Shaughnessy <RealEmmettS@users.noreply.github.com>
Depends: libgtk-4-1 (>= 4.8), libepoxy0, libcurl4 (>= 7.85), libx11-6, libxss1, libwayland-client0, libstdc++6, libgl1, libpulse0
Description: Evolving mathematical artwork and screen saver
END
dpkg-deb --root-owner-group --build "$root" "$out.deb"
dir="$work/AppDir"
mkdir -p "$dir/lib"
cp -a "$root/usr" "$dir"
cp linux/glimlow.desktop docs/icon.png "$dir/"
mv "$dir/icon.png" "$dir/glimlow.png"
cp "$dir/glimlow.png" "$dir/.DirIcon"
# Keep system GPU drivers and libc on the host.
ldd "$dir/usr/bin/glimlow" | awk '$2=="=>" && $3~/^\// {print $3}' | while read -r so; do
    case "$(basename "$so")" in
        libc.so.*|libm.so.*|libpthread.so.*|libdl.so.*|librt.so.*|libGL*.so.*|libEGL*.so.*|libdrm*.so.*|libgbm.so.*|libresolv.so.*) continue;;
    esac
    cp -L "$so" "$dir/lib/"
done
cat > "$dir/AppRun" <<'END'
#!/bin/sh
base=$(dirname "$(readlink -f "$0")")
export LD_LIBRARY_PATH="$base/lib:${LD_LIBRARY_PATH:-}"
exec "$base/usr/bin/glimlow" "$@"
END
chmod +x "$dir/AppRun"
curl -fsSL --retry 3 "https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-$(uname -m)" -o "$work/runtime"
echo "$hash  $work/runtime" | sha256sum -c -
mksquashfs "$dir" "$work/image" -noappend -all-root -comp gzip -no-progress
cat "$work/runtime" "$work/image" > "$out.AppImage"
chmod +x "$out.AppImage"
