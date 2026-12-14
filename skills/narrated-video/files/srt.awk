# the film's captions from mix/cues.txt (start|length|text a beat): a cue a sentence, a sentence over 84 letters
# split at the comma or colon nearest its middle, a cue over 42 letters in two lines; each cue's time its share of
# the beat's voice by its letters
function abs(x) { return x < 0 ? -x : x }
function fmt(t,   ms, h, m, s) {
    ms = int(t * 1000 + 0.5)
    h = int(ms / 3600000); ms -= h * 3600000
    m = int(ms / 60000); ms -= m * 60000
    s = int(ms / 1000); ms -= s * 1000
    return sprintf("%02d:%02d:%02d,%03d", h, m, s, ms)
}
function wrap(s,   L, mid, best, i) {
    L = length(s)
    if (L <= 42) {
        return s
    }
    mid = int(L / 2)
    best = -1
    for (i = 1; i <= L; i++) {
        if (substr(s, i, 1) == " " && (best < 0 || abs(i - mid) < abs(best - mid))) {
            best = i
        }
    }
    if (best < 0) {
        return s
    }
    return substr(s, 1, best - 1) "\n" substr(s, best + 1)
}
function cut(s,   L, mid, best, i, two) {
    L = length(s)
    if (L <= 84) {
        cue[++nc] = s
        return
    }
    mid = int(L / 2)
    best = -1
    for (i = 2; i < L; i++) {
        two = substr(s, i, 2)
        if ((two == ", " || two == ": ") && (best < 0 || abs(i - mid) < abs(best - mid))) {
            best = i
        }
    }
    if (best < 0) {
        for (i = 1; i <= L; i++) {
            if (substr(s, i, 1) == " " && (best < 0 || abs(i - mid) < abs(best - mid))) {
                best = i
            }
        }
        if (best < 0) {
            cue[++nc] = s
            return
        }
        cut(substr(s, 1, best - 1))
        cut(substr(s, best + 1))
        return
    }
    cut(substr(s, 1, best))
    cut(substr(s, best + 2))
}
BEGIN {
    FS = "|"
    n = 0
}
{
    st = $1 + 0
    len = $2 + 0
    rest = $3
    nc = 0
    split("", cue)
    while ((p = match(rest, /[.?!] /)) > 0) {
        cut(substr(rest, 1, p))
        rest = substr(rest, p + 2)
    }
    if (length(rest) > 0) {
        cut(rest)
    }
    tot = 0
    for (i = 1; i <= nc; i++) {
        tot += length(cue[i])
    }
    t = st
    for (i = 1; i <= nc; i++) {
        d = len * length(cue[i]) / tot
        e = (i == nc) ? st + len + 0.3 : t + d - 0.04
        printf "%d\n%s --> %s\n%s\n\n", ++n, fmt(t), fmt(e), wrap(cue[i])
        t += d
    }
}
