#!/usr/bin/env bash
# Produce local release assets only. Never tag, push or submit to a store.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$root"
VERSION="$(<VERSION)"
export VERSION
[[ "$VERSION" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "Invalid VERSION" >&2; exit 1; }
for cmd in nfpm makepkg bsdtar zstd; do
  command -v "$cmd" >/dev/null || { echo "Missing $cmd. See docs/development.md." >&2; exit 1; }
done
out="${1:-dist/v$VERSION}"
mkdir -p "$out"
out="$(realpath "$out")"
stage="$(mktemp -d)"
trap 'rm -rf -- "$stage"' EXIT
name=kde-rounded-setup
base="$name-$VERSION"
bash scripts/package.sh "$stage/$base.tar.gz"
cd "$stage"
tar -xzf "$base.tar.gz"
for type in deb rpm; do
  nfpm package --config "$name/packaging/nfpm.yaml" --packager "$type" --target "$stage/"
done
mkdir aur
hash="$(sha256sum "$base.tar.gz" | cut -d' ' -f1)"
sed -e "s/@VERSION@/$VERSION/g" -e "s/@SHA256@/$hash/g" "$name/packaging/aur/PKGBUILD.in" > aur/PKGBUILD
(
  cd aur
  makepkg --printsrcinfo > .SRCINFO
  # The Arch package ships source. Its runtime build dependencies are
  # resolved by pacman on the target system.
  SRCDEST="$stage" PKGDEST="$stage" BUILDDIR="$stage/build" PKGEXT=.pkg.tar.zst \
    makepkg --nodeps --clean --noconfirm
)
tar --owner=0 --group=0 --numeric-owner --mtime=@0 -cf - aur/PKGBUILD aur/.SRCINFO |
  gzip -n > "$base-aur.tar.gz"
mkdir kde-store
cp "$name/packaging/kde-store.md" kde-store/listing.md
cp "$name"/docs/screenshots/{combined-settings-dark,combined-settings,advanced,shared}.png kde-store/
tar --sort=name --owner=0 --group=0 --numeric-owner --mtime=@0 -cf - kde-store |
  gzip -n > "$base-kde-store.tar.gz"
python3 "$name/tests/test-release.py" "$stage"
sha256sum ./*.tar.gz ./*.deb ./*.rpm ./*.pkg.tar.zst > SHA256SUMS
cp -- ./*.tar.gz ./*.deb ./*.rpm ./*.pkg.tar.zst SHA256SUMS "$out/"
(cd "$out" && sha256sum -c SHA256SUMS)
echo "Verified release in $out"
