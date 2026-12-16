#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-or-later
# Build and check trcdec inside a BSD virtual machine:  bsd.sh freebsd|openbsd|netbsd
# The image is the newest amd64 one of github.com/vmactions/OS-builder, kept in the cache directory and opened
# with -snapshot, so a run leaves it as it was. The machine gets the sources over ssh and nothing else of the
# host. Needs curl, zstd, ssh and qemu-system-x86_64 with KVM.
# Exit: that of "make && sh tests/portable.sh" in the machine; 2 if it could not be fetched or did not come up.
set -u
cd "$(dirname "$0")/../.." || exit 2
os=${1:-}
case $os in freebsd|openbsd|netbsd) ;; *) echo "usage: bsd.sh freebsd|openbsd|netbsd" >&2; exit 2;; esac
CACHE=${XDG_CACHE_HOME:-$HOME/.cache}/trcdec-port/bsd
mkdir -p "$CACHE" || exit 2

# newest image without an architecture suffix, and its key
urls=$(curl -fsSL "https://api.github.com/repos/vmactions/$os-builder/releases/latest" |
       sed -n 's/.*"browser_download_url": *"\([^"]*\)".*/\1/p')
img=$(echo "$urls" | grep "/$os-[0-9.]*\.qcow2\.zst\$" | sort -V | tail -n 1)
[ -n "$img" ] || { echo "bsd.sh: no image found for $os" >&2; exit 2; }
name=$(basename "$img" .qcow2.zst)
key=$(echo "$urls" | grep "/$name-host\.id_rsa\$")
if [ ! -s "$CACHE/$name.qcow2" ]; then
  echo "fetching $name" >&2
  curl -fsSL -o "$CACHE/$name.qcow2.zst" "$img" && zstd -dq --rm "$CACHE/$name.qcow2.zst" || exit 2
fi
[ -s "$CACHE/$name.key" ] || { curl -fsSL -o "$CACHE/$name.key" "$key" && chmod 600 "$CACHE/$name.key"; } || exit 2

# the network card each image is set up for
case $os in openbsd) nic=virtio-net-pci;; *) nic=e1000;; esac
port=$((20000 + $$ % 10000))
pidfile=$CACHE/$name.pid
trap 'kill "$(cat "$pidfile" 2>/dev/null)" 2>/dev/null; rm -f "$pidfile"' EXIT
trap 'exit 130' INT TERM HUP
# restrict=on: the machine reaches neither the host nor the network; only the forwarded ssh port exists
qemu-system-x86_64 -enable-kvm -cpu host -m 2048 -smp 2 -display none -snapshot \
  -drive "file=$CACHE/$name.qcow2,if=virtio,format=qcow2" \
  -nic "user,model=$nic,restrict=on,hostfwd=tcp:127.0.0.1:$port-:22" \
  -pidfile "$pidfile" -daemonize || exit 2

vm() {
  ssh -q -F /dev/null -p "$port" -i "$CACHE/$name.key" -o IdentitiesOnly=yes -o ForwardAgent=no \
      -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null \
      -o ConnectTimeout=5 -o BatchMode=yes root@127.0.0.1 "$@"
}
n=0
until vm true 2>/dev/null; do
  n=$((n + 1))
  [ $n -lt 60 ] || { echo "bsd.sh: $name did not come up in 5 minutes" >&2; exit 2; }
  sleep 5
done

echo "== $name: $(vm 'uname -srm; cc --version 2>&1 | head -n 1' | tr '\n' ' ')"
tar cf - src tests Makefile | vm 'rm -rf trcdec && mkdir trcdec && cd trcdec && tar xf - && make && sh tests/portable.sh'
