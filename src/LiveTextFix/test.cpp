// Runs the kext's own page code over the real shared cache file, on copies of its pages.
#include "patch.hpp"
#include <stdio.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
int main(int c, char **v) {
	for (auto &l : LTF::kLines) if (strlen(l.find) != strlen(l.repl)) { printf("LENGTH MISMATCH\n"); return 1; }
	unsigned places = 0, pages = 0, chunks = 0, left = 0, stray = 0, badundo = 0; size_t total = 0; clock_t t = clock();
	for (int a = 1; a < c; a++) {
		int f = open(v[a], O_RDONLY); struct stat s; if (f < 0 || fstat(f, &s)) return 1;
		auto *m = (const uint8_t *)mmap(0, s.st_size, PROT_READ, MAP_PRIVATE, f, 0); if (m == MAP_FAILED) return 1;
		long lastChunk = -1; static uint8_t two[8192]; long prev = -2;
		for (off_t o = 0; o + 4096 <= s.st_size; o += 4096) {
			memcpy(two + 4096, m + o, 4096); static uint8_t cp[4096]; memcpy(cp, two + 4096, 4096); if (LTF::patchPage(cp, true)) stray++; memcpy(cp, two + 4096, 4096); unsigned n = LTF::patchPage(two + 4096); memcpy(cp, two + 4096, 4096); if (n && LTF::patchPage(cp, true) != n) badundo++; if (memcmp(cp, m + o, 4096)) badundo++;
			if (n) { places += n; pages++; if (o / 65536 != lastChunk) { chunks++; lastChunk = o / 65536; } }
			if (n || prev == o - 4096) { // joined with the page before: no broken line may remain, cut ones included
				for (int i = 4096 - 80; i < 8192 - 19; i++) if (!memcmp(two + i, "__asm(\"air.convert.", 19) && memcmp(two + i, "__asm(\"air.convert.f.v8", 23)) left++;
				if (n) prev = o; }
			memcpy(two, two + 4096, 4096); total++;
		}
		munmap((void *)m, s.st_size);
	}
	printf("pages checked %zu, places %u, pages changed %u, 64K chunks %u, broken lines left %u, %.0f ns per page\n", total, places, pages, chunks, left, (double)(clock() - t) / CLOCKS_PER_SEC * 1e9 / total);
	printf("undo problems %u, untouched pages an undo would change %u\n", badundo, stray); return left || badundo || stray;
}
