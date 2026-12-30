#!/bin/sh
# tests/again.c runs a test again only if it failed while the machine stood still, never one that crashed.
set -e
cd "$(dirname "$0")"
d=$(mktemp -d); trap 'rm -rf "$d"' EXIT
C="${CC:-cc} -std=c11 -Wall -Wextra -Werror -D_DEFAULT_SOURCE -D_DARWIN_C_SOURCE"
$C again.c -o "$d/again"
cat > "$d/t.c" <<'E'
#include <assert.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int main(int argc, char **argv)   /* <the runs so far> <how it fails> <runs that fail> [stall] */
{
    FILE *f = fopen(argv[1], "a");
    fputc('.', f);
    fflush(f);
    if (ftell(f) > atoi(argv[3])) return 0;
    if (argc > 4) { kill(getppid(), SIGSTOP); usleep(60000); kill(getppid(), SIGCONT); usleep(20000); }   /* again stands still */
    if (!strcmp(argv[2], "exit")) return 1;
    if (!strcmp(argv[2], "assert")) assert(!"in time");
    if (!strcmp(argv[2], "kill")) raise(SIGKILL);
    if (!strcmp(argv[2], "memory")) { char *volatile p = malloc(4); free(p); return p[1]; }
    int volatile big = 0x7fffffff;
    return big + argc;   /* undefined */
}
E
$C -g -fsanitize=address,undefined -fno-sanitize-recover=all "$d/t.c" -o "$d/t"
is() {   # <0 passes, 1 fails> <runs> <how it fails> <runs that fail> [stall]
    rm -f "$d/n"; want=$1 runs=$2; shift 2
    r=0; "$d/again" "$d/t" "$d/n" "$@" > "$d/out" 2>&1 || r=$?
    n=$(wc -c < "$d/n" | tr -d ' ')
    [ "$r $n" = "$want $runs" ] || { echo "FAIL: $*: result $r after $n runs, not $want after $runs"; cat "$d/out"; exit 1; }
}
is 0 1 exit 0
is 0 3 exit 2 stall
is 0 3 assert 2 stall
is 1 9 exit 99 stall
is 1 1 kill 2 stall
is 1 1 memory 2 stall
is 1 1 undefined 2 stall
echo "again: ok"
