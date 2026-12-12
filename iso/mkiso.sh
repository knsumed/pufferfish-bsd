#!/bin/ksh
#
# mkiso.sh: build the Pufferfish BSD install ISO. Run it as root on OpenBSD,
# of the same release and architecture as the ISO.
#
#	iso/mkiso.sh [-m mirror] [-o file.iso]
#
# It takes OpenBSD's install kernel (bsd.rd), checks its signature, swaps
# OpenBSD's installer in the ramdisk for the Pufferfish one, gzips the kernel
# and makes an ISO that boots with BIOS and UEFI, from a CD, a USB stick or
# Ventoy. The sets and packages are fetched from the network during the
# install, so the ISO stays at about 6 MB.
#
# Copyright (c) 2026 The Pufferfish BSD project. ISC licence, see LICENSE.

set -o errexit -o nounset -o pipefail

V=$(uname -r) A=$(machine)
R=${V%.*}${V#*.}
MIRROR=https://cdn.openbsd.org/pub/OpenBSD
TOP=$(cd "$(dirname "$0")/.." && pwd)
OUT=$PWD/pufferfish-$V-$A.iso
W= VND=

while getopts m:o: o; do
	case $o in
	m)	MIRROR=$OPTARG ;;
	o)	OUT=$OPTARG ;;
	*)	print -u2 "usage: mkiso.sh [-m mirror] [-o file.iso]"; exit 1 ;;
	esac
done

err() { print -u2 "mkiso: $*"; exit 1; }
say() { print "mkiso: $*"; }
cleanup() {
	set +o errexit
	[[ -n $W ]] && { umount $W/mnt 2>/dev/null; umount $W/efi 2>/dev/null; }
	[[ -n $VND ]] && vnconfig -u $VND 2>/dev/null
	[[ -n $W ]] && rm -rf $W
	return 0
}
trap cleanup EXIT

(($(id -u) == 0)) || err "run me as root"
[[ $(uname -s) == OpenBSD ]] || err "run me on OpenBSD"
W=$(mktemp -d /tmp/mkiso.XXXXXXXXXX)
mkdir -p $W/cd/$V/$A $W/cd/etc $W/mnt $W/efi
cd $W

say "fetching bsd.rd from $MIRROR"
ftp -V -o SHA256.sig $MIRROR/$V/$A/SHA256.sig
ftp -V -o bsd.rd $MIRROR/$V/$A/bsd.rd
signify -Cp /etc/signify/openbsd-$R-base.pub -x SHA256.sig bsd.rd >/dev/null ||
	err "bsd.rd: bad signature"

# The kernel comes gzipped; rdsetroot wants it plain.
if gzip -t bsd.rd 2>/dev/null; then
	gzip -dc bsd.rd >bsd
else
	cp bsd.rd bsd
fi
rdsetroot -x bsd rd.fs

VND=$(vnconfig rd.fs)
mount /dev/${VND}a mnt

say "swapping the installer"
# OpenBSD's installer: install, upgrade and autoinstall are links to it.
rm -f mnt/install.sub mnt/install.md mnt/install mnt/upgrade mnt/autoinstall
install -m 755 $TOP/installer/pufferfish-install mnt/pufferfish-install
if [[ -x $TOP/wall/obj/pufferfish-wall ]]; then
	install -m 755 $TOP/wall/obj/pufferfish-wall mnt/pufferfish-wall
elif [[ -x $TOP/wall/pufferfish-wall ]]; then
	install -m 755 $TOP/wall/pufferfish-wall mnt/pufferfish-wall
else
	say "warning: no pufferfish-wall binary (cd wall && make), the desktop gets a plain black background"
fi
[[ -f $TOP/kernel/$A/PUFFERFISH ]] &&
	install -m 644 $TOP/kernel/$A/PUFFERFISH mnt/PUFFERFISH
[[ -f $TOP/kernel/pufferfish-kernel ]] &&
	install -m 755 $TOP/kernel/pufferfish-kernel mnt/pufferfish-kernel

# Start the Pufferfish installer instead of OpenBSD's prompt. Keep the
# ramdisk's own set-up (the part before the prompt), drop the rest.
P=mnt/.profile
grep -q 'Welcome to the OpenBSD' $P || err ".profile: no OpenBSD prompt to replace"
awk '/Welcome to the OpenBSD/ { exit } { print }' $P >$W/profile
# Drop the unclosed blocks the prompt was in, if any.
cat >>$W/profile <<'EOF'
	# Pufferfish BSD: our installer, and a shell when it quits.
	cd /
	/pufferfish-install
	echo "Pufferfish installer exited. 'exec /pufferfish-install' starts it again."
fi
EOF
install -m 644 $W/profile $P
df -k mnt | tail -1
umount mnt
vnconfig -u $VND; VND=

rdsetroot bsd rd.fs
gzip -9n -c bsd >cd/$V/$A/bsd.rd

say "making the boot images"
cp /usr/mdec/cdbr /usr/mdec/cdboot cd/$V/$A/
print "set image /$V/$A/bsd.rd" >cd/etc/boot.conf
dd if=/dev/zero of=cd/$V/$A/eficdboot bs=64k count=5 2>/dev/null
VND=$(vnconfig cd/$V/$A/eficdboot)
newfs_msdos -L EFIBOOT /dev/r${VND}c >/dev/null
mount -t msdos /dev/${VND}c efi
mkdir -p efi/efi/boot
cp /usr/mdec/BOOTX64.EFI /usr/mdec/BOOTIA32.EFI efi/efi/boot/
umount efi
vnconfig -u $VND; VND=

say "making $OUT"
makefs -t cd9660 -o "rockridge,label=PUFFERFISH_$R" \
    -o "bootimage=i386;cd/$V/$A/cdbr,no-emul-boot,allow-multidot" \
    -o "bootimage=efi;cd/$V/$A/eficdboot,no-emul-boot" \
    $OUT cd
ls -l $OUT
sha256 $OUT
