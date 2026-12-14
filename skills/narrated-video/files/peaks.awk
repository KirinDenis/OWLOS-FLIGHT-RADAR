# each burst of a stem over -45 LUFS-M: its start and its loudest 100 ms (nan and inf lines skipped)
/pts_time/ { split($3, a, ":"); t = a[2] + 0 }
/r128\.M=/ {
    split($0, b, "=")
    if (b[2] !~ /^-?[0-9]/) { next }
    m = b[2] + 0
    if (m > -45) {
        if (!n || t > last + 1.5) { if (n) { printf "%6.1fs  peak %.1f\n", st, pk } st = t; pk = m; n = 1 }
        if (m > pk) { pk = m }
        last = t
    }
}
END { if (n) { printf "%6.1fs  peak %.1f\n", st, pk } }
