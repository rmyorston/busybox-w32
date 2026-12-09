#!/bin/sh
#
# Create a makefile for Microsoft's NMAKE from a busybox build done with
# the usual kbuild machinery (GNU make) and Microsoft Visual C++, so that
# busybox can then be built for the same configuration with nothing but
# Visual Studio (or its Build Tools).
#
# Usage:  msvc/mknmake.sh BUILDDIR
#
# BUILDDIR must hold a completed out-of-tree build of a configuration
# with CONFIG_COMPILER_MSVC, made from this source tree:  see
# msvc/README.  This writes msvc/nmake/busybox.mak and copies the headers
# that kbuild generated (autoconf.h, applet tables, usage texts, ...) to
# msvc/nmake/include/.  Then, in a Visual Studio developer command prompt
# at the top of the source tree:
#
#   nmake -f msvc\nmake\busybox.mak
#
# The nmake build compiles exactly the files, with exactly the options,
# that the kbuild build did.  To change the configuration, run kbuild
# and this script again.
#

set -e

if [ $# -ne 1 ] || [ ! -f "$1/.config" ]; then
	echo "usage: $0 BUILDDIR" >&2
	exit 1
fi

b=$(cd "$1" && pwd)
src=$(cd "$(dirname "$0")/.." && pwd)

if [ "$b" = "$src" ]; then
	echo "$0: needs an out-of-tree build (make O=... or KBUILD_SRC=...)" >&2
	exit 1
fi
if ! grep -q '^CONFIG_COMPILER_MSVC=y' "$b/.config"; then
	echo "$0: $b is not a build with CONFIG_COMPILER_MSVC" >&2
	exit 1
fi
link_cmd="$b/.busybox_unstripped.exe.cmd"
if [ ! -f "$link_cmd" ]; then
	echo "$0: $b has not been built (no $link_cmd)" >&2
	exit 1
fi

out=$src/msvc/nmake
gen=$out/include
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
} | awk -v src="$src" -v b="$b" -v version="$version" \
	-v gen='msvc\\nmake\\include' -v defs="$gen/autoconf.h" '

# backslashes, for cmd.exe
function bs(p) {
	gsub(/\//, "\\", p)
	return p
}

function dirname(p) {
	if (p !~ /\\/)
		return ""
	sub(/\\[^\\]*$/, "", p)
	return p
}

# Map a path from the kbuild build to one for the nmake build.
function map(p) {
	if (index(p, src "/") == 1)
		return bs(substr(p, length(src) + 2))
	if (index(p, b "/") == 1)
		p = substr(p, length(b) + 2)
	if (p == "include")
		return gen
	if (p == "include/autoconf.h")
		return gen "\\autoconf.h"
	# a file in the build directory:  objects, libraries
	sub(/\.o$/, ".obj", p)
	sub(/\/lib\.a$/, "/lib.lib", p)
	return "$(O)\\" bs(p)
}

function adddir(d) {
	while (d != "" && d != "$(O)" && !(d in dirs)) {
		dirs[d] = 1
		d = dirname(d)
	}
}

# Turn a compiler command (msvc/msvc cc ...) into cl.exe flags common
# to every object:  drop the dependency file options, -c, -o, the source
# file, the KBUILD_* defines and the -I pair kbuild adds for the
# directory of the object.  Defines of quoted strings go into
# autoconf.h, as cmd.exe would strip the quotes.
function ccflags(n, t, objdir,    i, f, p, nm, v, skipped) {
	f = ""
	for (i = 4; i <= n; i++) {	# "OBJ" .../msvc/msvc cc ...
		if (t[i] == "&&")
			break
		if (t[i] == "-c" || t[i] ~ /^-Wp,/)
			continue
		if (t[i] == "-o") {
			i++
			continue
		}
		if (t[i] == "-include") {
			f = f " -FI" map(t[++i])
			continue
		}
		if (t[i] ~ /^-I/) {
			p = substr(t[i], 3)
			# the "-I$(srctree)/DIR -IDIR" kbuild adds for the
			# directory of the object:  not wanted (shell/math.h would hide
			# <math.h>)
			if (!skipped && index(p, src "/") == 1 &&
			    t[i + 1] == "-I" substr(p, length(src) + 2) &&
			    map(p) == objdir) {
				skipped = 1
				i++
				continue
			}
			if (p !~ /^\// && p != "include")
				continue	# build directory:  no sources
			p = map(p)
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
		f = f " " t[i]
	}
	return f
}

$1 == "OBJ" {
	n = split($0, t, " ")
	obj = source = ""
	for (i = 3; i <= n; i++) {
		if (t[i] == "-o")
			obj = t[i + 1]
		if (t[i] ~ /\.(c|rc)$/ && index(t[i], src "/") == 1)
			source = t[i]
	}
	if (t[3] == "rc") {
		# msvc/msvc rc [OPTIONS] INPUT OUTPUT
		o = map(t[n])
		sub(/\.obj$/, ".res", o)
		r = "$(RC) -nologo -I" dirname(map(source))
		for (i = 4; i < n; i++) {
			if (t[i] ~ /^--include-dir=/)
				r = r " -I" map(substr(t[i], 15))
			else if (t[i] ~ /^-/)
				r = r " " t[i]
		}
		res[o] = map(source)
		rescmd[o] = r " -fo$@ " map(source)
		resmap[map(t[n])] = o
		adddir(dirname(o))
		next
	}
	if (t[3] != "cc")
		next
	o = map(obj)
	f = ccflags(n, t, dirname(map(source)))
	if (cflags == "")
		cflags = f
	else if (f != cflags) {
		printf("mknmake: %s was compiled with different options:\n%s\n",
			obj, f) > "/dev/stderr"
		bad = 1
	}
	objsrc[o] = map(source)
	objs[++nobjs] = o
	adddir(dirname(o))
	next
}

$1 == "LIB" {
	# rm -f X; .../msvc/msvc ar rcs X OBJECTS...
	n = split($0, t, " ")
	for (i = 1; i <= n && t[i] != "rcs"; i++)
		;
	l = map(t[++i])
	members[l] = ""
	for (i++; i <= n; i++)
		members[l] = members[l] " " map(t[i])
	next
}

$1 == "BUILTIN" {
	# "cp applets/applets.o applets/built-in.o" or an empty archive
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

	if (nq) {
		print "" >> defs
		print "/* Defines from the kbuild command line, for nmake */" >> defs
		for (nm in qdefs)
			printf("#define %s %s\n", nm, qdefs[nm]) >> defs
	}

	print "# NMAKE makefile for busybox " version ", generated by msvc/mknmake.sh"
	print "# from a kbuild build of the same configuration.  Do not edit."
	print "#"
	print "# Build in a Visual Studio developer command prompt, from the top of"
	print "# the source tree:"
	print "#"
	print "#   nmake -f msvc\\nmake\\busybox.mak"
	print "#"
	print "# The x64 prompt builds a 64-bit busybox.exe, the x86 one a 32-bit one."
	print "# Header files aren'"'"'t tracked:  after changing one, run nmake with the"
	print "# clean target first."
	print ""
	print "O = nbuild"
	print "CC = cl"
	print "RC = rc"
	# -I. so that the -FI paths, relative to the top of the tree, work
	print "CFLAGS = -nologo" cflags " -I."
	print ""
	print "all: dirs $(O)\\busybox.exe"
	print ""
	print "clean:"
	print "\t-if exist $(O) rmdir /s /q $(O)"
	print ""

	nd = 0
	for (d in dirs)
		dl[++nd] = d
	for (i = 2; i <= nd; i++)
		for (j = i; j > 1 && dl[j - 1] > dl[j]; j--) {
			tmp = dl[j]; dl[j] = dl[j - 1]; dl[j - 1] = tmp
		}
	print "dirs:"
	print "\t@if not exist $(O) mkdir $(O)"
	for (i = 1; i <= nd; i++)
		print "\t@if not exist " dl[i] " mkdir " dl[i]
	print ""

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
			printf(" \\\n\t%s", mm[j])
		print ""
		print "\tlib -nologo -OUT:$@ @<<"
		for (j = 1; j <= m; j++)
			print mm[j]
		print "<<"
		print ""
	}

	# the link:  msvc/msvc link -o OUT [options] [files] [-lLIB]
	deps = ""
	lnk = ""
	for (i = 4; i <= nlink; i++) {
		k = linkt[i]
		if (k == "-o") {
			i++
			continue
		}
		if (k ~ /^-MAP:/) {
			lnk = lnk "-MAP:$(O)\\busybox.exe.map\n"
			continue
		}
		if (k ~ /^-l/) {
			lnk = lnk substr(k, 3) ".lib\n"
			continue
		}
		if (k ~ /^-/) {
			lnk = lnk k "\n"
			continue
		}
		a = map(k)
		if (a in builtin)
			a = builtin[a]
		if (a in resmap)
			a = resmap[a]
		else if (a ~ /lib\.lib$/) {
			if (!(a in members) || members[a] == "")
				continue	# empty library
		} else if (a ~ /built-in\.obj$/)
			continue		# empty archive
		deps = deps " " a
		lnk = lnk a "\n"
	}
	m = split(deps, dd, " ")
	printf("$(O)\\busybox.exe:")
	for (j = 1; j <= m; j++)
		printf(" \\\n\t%s", dd[j])
	print ""
	print "\tlink -nologo -OUT:$@ @<<"
	printf("%s", lnk)
	print "<<"
	print ""

	for (o in res) {
		print o ": " res[o]
		print "\t" rescmd[o]
		print ""
	}

	for (i = 1; i <= nobjs; i++) {
		o = objs[i]
		print o ": " objsrc[o]
		print "\t$(CC) $(CFLAGS) -Fo$@ -c " objsrc[o]
		print ""
	}
}
' > "$out/busybox.mak.tmp"
mv "$out/busybox.mak.tmp" "$out/busybox.mak"

echo "wrote msvc/nmake/busybox.mak and msvc/nmake/include/"
