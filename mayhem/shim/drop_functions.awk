# Drops the top-level function definitions named in `drop` (space separated) from a C++ source file.
# Used to leave out the locale/errno-table parts of LibC string.cpp, which need banan's own libc headers.
BEGIN { n = split(drop, names, " "); for (i = 1; i <= n; i++) skip_name[names[i]] = 1 }
{
	if (!skipping && match($0, /^[A-Za-z_][A-Za-z_0-9 \*]*[ \*]([a-z_0-9]+)\(/)) {
		head = substr($0, 1, RLENGTH - 1)
		k = split(head, parts, /[ \*]+/)
		fname = parts[k]
		if ((fname in skip_name) && $0 !~ /;[ \t]*$/) skipping = 1
	}
	if (!skipping) print
	if (skipping && $0 ~ /^}/) skipping = 0
}
