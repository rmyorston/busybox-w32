#!/bin/sh
#
# Create a makefile for Open Watcom's wmake from a busybox build done with
# the usual kbuild machinery (GNU make), so that busybox can then be built
# for the same configuration with nothing but Open Watcom.
#
# Usage:  watcom/mkwmake.sh BUILDDIR [NAME]
#
# BUILDDIR must hold a completed out-of-tree build of a configuration
# with CONFIG_COMPILER_WATCOM, made from this source tree, e.g.
#
#   mkdir /tmp/bw && cd /tmp/bw
#   make -f /path/to/busybox-w32/Makefile KBUILD_SRC=/path/to/busybox-w32 \
#        watcom386_win32_defconfig
#   make
#   /path/to/busybox-w32/watcom/mkwmake.sh /tmp/bw
#
# It writes watcom/wmake/NAME.mk and copies the headers that kbuild
# generated (autoconf.h, applet tables, usage texts, ...) to
# watcom/wmake/NAME/.  NAME defaults to "win32" or "linux", depending on
# the platform.  Then, from the top of the source tree:
#
#   wmake -f watcom/wmake/NAME.mk
#
# The wmake build compiles exactly the files, with exactly the options,
# that the kbuild build did.  To change the configuration, run kbuild
# and this script again.
#

set -e

if [ $# -lt 1 ] || [ ! -f "$1/.config" ]; then
	echo "usage: $0 BUILDDIR [NAME]" >&2
	exit 1
fi

b=$(cd "$1" && pwd)
src=$(cd "$(dirname "$0")/.." && pwd)

if [ "$b" = "$src" ]; then
	echo "$0: needs an out-of-tree build (make O=... or KBUILD_SRC=...)" >&2
	exit 1
fi
if ! grep -q '^CONFIG_COMPILER_WATCOM=y' "$b/.config"; then
	echo "$0: $b is not a build with CONFIG_COMPILER_WATCOM" >&2
	exit 1
fi
if grep -q '^CONFIG_PLATFORM_MINGW32=y' "$b/.config"; then
	platform=win32
	exe=busybox.exe
	link_cmd="$b/.busybox_unstripped.exe.cmd"
else
	platform=linux
	exe=busybox
	link_cmd="$b/.busybox_unstripped.cmd"
fi
if [ ! -f "$link_cmd" ]; then
	echo "$0: $b has not been built (no $link_cmd)" >&2
	exit 1
fi
if [ -z "$WATCOM" ]; then
	echo "$0: WATCOM must be set as it was for the build" >&2
	exit 1
fi
watcom=$(echo "$WATCOM" | sed 's|\\|/|g; s|/*$||')

name=${2:-$platform}
out=$src/watcom/wmake
gen=$out/$name
mkdir -p "$gen"

# --- generated headers ----------------------------------------------------

rm -f "$gen"/*.h
for f in "$b"/include/*.h; do
	case "${f##*/}" in
	usage.h)	;;	# only used by applets/individual.c
	*)		cp "$f" "$gen/" ;;
	esac
done

# --- the makefile ---------------------------------------------------------

version=$(sed -n 's/^#define BB_VER "\(.*\)"/\1/p' "$b/include/BB_VER.h")

# The first line of each object's .cmd file is the command kbuild used to
# build it;  library members and the link come from the lib.a and link
# .cmd files.
{
	find "$b" -name '.*.o.cmd' | sort | while read -r f; do
		sed -n '1s/^cmd_[^ ]* := /OBJ /p' "$f"
	done
	find "$b" -name '.lib.a.cmd' | sort | while read -r f; do
		sed -n '1s/^cmd_[^ ]* := /LIB /p' "$f"
	done
	find "$b" -name '.built-in.o.cmd' | sort | while read -r f; do
		sed -n '1s/^cmd_[^ ]* := /BUILTIN /p' "$f"
	done
	sed -n '1s/^cmd_[^ ]* := /LINK /p' "$link_cmd"
} | awk -v src="$src" -v b="$b" -v W="$watcom" -v exe="$exe" \
	-v gen="watcom/wmake/$name" -v name="$name" -v version="$version" \
	-v defs="$gen/autoconf.h" '

function dirname(p) {
	if (p !~ /\//)
		return ""
	sub(/\/[^\/]*$/, "", p)
	return p
}

# Map a path from the kbuild build to one for the wmake build.
function map(p) {
	if (index(p, src "/") == 1)
		return substr(p, length(src) + 2)
	if (index(p, W "/") == 1)
		return "$(%WATCOM)/" substr(p, length(W) + 2)
	if (index(p, b "/") == 1)
		p = substr(p, length(b) + 2)
	if (p == "include")
		return gen
	# a file in the build directory:  objects, libraries
	sub(/\.o$/, ".obj", p)
	sub(/\/lib\.a$/, "/lib.lib", p)
	sub(/^lib\.a$/, "lib.lib", p)
	return "$(O)/" p
}

function adddir(d) {
	while (d != "" && !(d in dirs)) {
		dirs[d] = 1
		d = dirname(d)
	}
}

# Turn a compiler command into flags common to every object:  drop the
# dependency file options, -c, -o, the source file, the KBUILD_* defines
# and the -I pair kbuild adds for the object'"'"'s own directory.  Defines of quoted strings
# go into autoconf.h, as wmake runs commands without a shell to remove
# the quotes.
function ccflags(n, t, objdir,    i, f, p, nm, v, skipped) {
	f = ""
	for (i = 3; i <= n; i++) {	# t[1] is "OBJ", t[2] the compiler
		if (t[i] == "&&")
			break
		if (t[i] == "-MD" || t[i] == "-c")
			continue
		if (t[i] == "-MF" || t[i] == "-o") {
			i++
			continue
		}
		if (t[i] == "-include") {
			f = f " -include " map(t[++i])
			continue
		}
		if (t[i] ~ /^-I/) {
			p = substr(t[i], 3)
			if (p !~ /^\// && p != "include")
				continue	# build directory:  no sources
			p = map(p)
			# kbuild adds "-I$(srctree)/DIR -IDIR" for the
			# own directory of the object
			# (before the -I options from CFLAGS)
			if (p == objdir && t[i + 1] == "-I" objdir && !skipped) {
				skipped = 1
				continue
			}
			f = f " -I" p
			continue
		}
		if (t[i] ~ /^-DKBUILD_/)
			continue
		if (t[i] ~ /^-D[A-Za-z0-9_]*=.*["'"'"']/) {
			nm = substr(t[i], 3)
			sub(/=.*/, "", nm)
			v = t[i]
			sub(/^[^=]*=/, "", v)
			gsub(/'"'"'/, "", v)
			if (!(nm in qdefs))
				nq++
			qdefs[nm] = v
			continue
		}
		if (t[i] ~ /\.c$/)
			continue
		if (index(t[i], W "/") == 1)
			t[i] = map(t[i])
		f = f " " t[i]
	}
	return f
}

$1 == "OBJ" {
	n = split($0, t, " ")
	# t[2] is the command
	for (i = 3; i <= n; i++) {
		if (t[i] == "-o")
			obj = t[i + 1]
		if (t[i] ~ /^-fo=/)
			obj = substr(t[i], 5)
		if (t[i] ~ /\.(c|rc)$/ && index(t[i], src "/") == 1)
			source = t[i]
	}
	if (t[2] == "wrc") {
		# resources:  wlink wants them as .res
		o = map(obj)
		sub(/\.obj$/, ".res", o)
		r = "wrc"
		for (i = 3; i <= n; i++) {
			if (t[i] == "&&")
				break
			if (t[i] ~ /^-i=/)
				r = r " -i=" map(substr(t[i], 4))
			else if (t[i] ~ /^-fo=/)
				r = r " -fo=$@"
			else if (t[i] ~ /\.rc$/)
				r = r " $[@"
			else
				r = r " " t[i]
		}
		res[o] = map(source)
		rescmd[o] = r
		resmap[map(obj)] = o
		adddir(dirname(o))
		next
	}
	if (t[2] != "owcc")
		next
	o = map(obj)
	f = ccflags(n, t, dirname(map(source)))
	if (cflags == "")
		cflags = f
	else if (f != cflags) {
		printf("mkwmake: %s was compiled with different options:\n%s\n",
			obj, f) > "/dev/stderr"
		bad = 1
	}
	objsrc[o] = map(source)
	objs[++nobjs] = o
	adddir(dirname(o))
	next
}

$1 == "LIB" {
	n = split($0, t, " ")
	for (i = 1; i <= n && t[i] != "-n"; i++)
		;
	l = map(t[++i])
	members[l] = ""
	for (i++; i <= n; i++)
		members[l] = members[l] " " map(t[i])
	next
}

$1 == "BUILTIN" {
	# "cp applets/applets.o applets/built-in.o" or an empty library
	n = split($0, t, " ")
	if (t[2] == "cp")
		builtin[map(t[4])] = map(t[3])
	next
}

$1 == "LINK" {
	nlink = split($0, linkt, " ")
	next
}

END {
	if (bad)
		exit 1

	# the quoted defines from the command line
	if (nq) {
		print "" >> defs
		print "/* Defines from the kbuild command line, for wmake */" >> defs
		for (nm in qdefs)
			printf("#define %s %s\n", nm, qdefs[nm]) >> defs
	}

	print "# wmake makefile for busybox " version ", generated by watcom/mkwmake.sh"
	print "# from a kbuild build of the same configuration.  Do not edit."
	print "#"
	print "# Build from the top of the source tree, with Open Watcom set up"
	print "# (the WATCOM environment variable set and its tools on the PATH):"
	print "#"
	print "#   wmake -f watcom/wmake/" name ".mk"
	print ""
	print "O = wbuild_" name
	print "CC = owcc"
	print "CFLAGS =" cflags
	print ""
	print "all: dirs $(O)/" exe " .SYMBOLIC"
	print "\t@%null"
	print ""
	print "clean: .SYMBOLIC"
	print "\t-rm -r -f $(O)"
	print ""

	# directories, parents first
	nd = 0
	for (d in dirs)
		dl[++nd] = d
	for (i = 2; i <= nd; i++)
		for (j = i; j > 1 && dl[j - 1] > dl[j]; j--) {
			tmp = dl[j]; dl[j] = dl[j - 1]; dl[j - 1] = tmp
		}
	print "dirs: .SYMBOLIC"
	for (i = 1; i <= nd; i++)
		print "\t@if not exist " dl[i] " mkdir " dl[i]
	print ""

	# libraries
	nl = 0
	for (l in members)
		if (members[l] != "")
			ll[++nl] = l
	for (i = 2; i <= nl; i++)
		for (j = i; j > 1 && ll[j - 1] > ll[j]; j--) {
			tmp = ll[j]; ll[j] = ll[j - 1]; ll[j - 1] = tmp
		}
	for (i = 1; i <= nl; i++) {
		l = ll[i]
		m = split(members[l], mm, " ")
		printf("%s:", l)
		for (j = 1; j <= m; j++)
			printf(" &\n\t%s", mm[j])
		print ""
		print "\t@if exist $@ rm -f $@"
		print "\twlib -q -n $@ @<<"
		for (j = 1; j <= m; j++)
			print "+" mm[j]
		print "<<"
		print ""
	}

	# the link
	deps = ""
	lnk = ""
	for (i = 1; i <= nlink; i++) {
		k = linkt[i]
		if (k == "LINK" || k == "wlink")
			continue
		if (k ~ /^@/) {
			lnk = lnk "@" map(substr(k, 2)) "\n"
			continue
		}
		a = linkt[++i]
		if (k == "name")
			a = "$@"
		else if (k == "option" && a ~ /^map=/)
			a = "map=$(O)/" exe ".map"
		else if (k == "option" && a ~ /^resource=/) {
			a = resmap[map(substr(a, 10))]
			deps = deps " " a
			a = "resource=" a
		} else if (k == "file") {
			a = map(a)
			if (a in builtin)
				a = builtin[a]
			deps = deps " " a
		} else if (k == "library" && a ~ /\//) {
			a = map(a)
			if (!(a in members) || members[a] == "")
				continue	# empty library
			deps = deps " " a
		}
		lnk = lnk k " " a "\n"
	}
	m = split(deps, dd, " ")
	printf("$(O)/%s:", exe)
	for (j = 1; j <= m; j++)
		printf(" &\n\t%s", dd[j])
	print ""
	print "\twlink @<<"
	printf("%s", lnk)
	print "<<"
	print ""

	# resources
	for (o in res) {
		print o ": " res[o] " .AUTODEPEND"
		print "\t" rescmd[o]
		print ""
	}

	# objects, in the order kbuild built them
	for (i = 1; i <= nobjs; i++) {
		o = objs[i]
		print o ": " objsrc[o] " .AUTODEPEND"
		print "\t$(CC) $(CFLAGS) -c -o $@ $[@"
		print ""
	}
}
' > "$out/$name.mk.tmp"
mv "$out/$name.mk.tmp" "$out/$name.mk"

echo "wrote watcom/wmake/$name.mk and watcom/wmake/$name/"
