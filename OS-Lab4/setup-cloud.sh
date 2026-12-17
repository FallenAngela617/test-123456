#!/bin/bash
# Debian 13 amd64 cloud image. Hashes from the signed trixie package index.
set -eu
cd "$(dirname "$0")"
mkdir -p .local
cd .local
while read -r hash path; do
  file=${path##*/}
  if ! echo "$hash  $file" | sha256sum -c --status; then
    curl -fsSL "https://deb.debian.org/debian/$path" -o "$file"
  fi
  echo "$hash  $file" | sha256sum -c -
  dpkg-deb -x "$file" .
done < ../qemu.sha256
cat >qemu-system-i386 <<'WRAPPER'
#!/bin/sh
base=$(dirname "$0")/usr
export LD_LIBRARY_PATH=$base/lib/x86_64-linux-gnu
exec "$base/bin/qemu-system-i386" -L "$base/share/seabios" -L "$base/share/qemu" "$@"
WRAPPER
chmod +x qemu-system-i386
./qemu-system-i386 --version
