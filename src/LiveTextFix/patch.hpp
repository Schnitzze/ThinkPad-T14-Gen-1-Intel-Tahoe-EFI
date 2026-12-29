// The broken lines of Apple's MPS shader sources and same-length corrected ones. No kernel headers: also used by the test.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
namespace LTF {
struct Line { const char *find; const char *repl; };
static const Line kLines[] = {
	{"uint4 air_convert__uint4(ushort4 val) __asm(\"air.convert.u.v4i32.u.v4i16\");",
	 "uint4 air_convert__uint4(ushort4 val) {return uint4(val);}                 "},
	{"ushort4 air_convert__ushort4(uint4 val) __asm(\"air.convert.u.v4i16.u.v4i32\");",
	 "ushort4 air_convert__ushort4(uint4 val) {return ushort4(val);}               "},
	{"float4 air_convert__float4(half4 val) __asm(\"air.convert.f.v4f32.f.v4f16\");",
	 "float4 air_convert__float4(half4 val) {return float4(val);}                "},
	{"half4 air_convert__half4(float4 val) __asm(\"air.convert.f.v4f16.f.v4f32\");",
	 "half4 air_convert__half4(float4 val) {return half4(val);}                 "},
};
static constexpr size_t kPage = 4096, kMinSuffix = 20;

// Skip table (Horspool) for a piece of text that every broken, or every corrected, line contains.
struct Anchor {
	const char *text; size_t len; uint8_t skip[256];
	constexpr Anchor(const char *t, size_t l) : text(t), len(l), skip() {
		for (size_t i = 0; i < 256; i++) skip[i] = static_cast<uint8_t>(l);
		for (size_t i = 0; i + 1 < l; i++) skip[static_cast<uint8_t>(t[i])] = static_cast<uint8_t>(l - 1 - i);
	}
};
static constexpr Anchor kBroken {" val) __asm(\"air.convert.", 25}, kCorrected {"4 val) {return ", 15};
static constexpr size_t kMaxLine = 80;

// Swaps lines that begin in [from, to), whole or cut by the page's end.
static inline unsigned swapFrom(uint8_t *page, size_t begin, size_t end, bool undo) {
	unsigned n = 0;
	for (size_t i = begin; i < end && i + 4 <= kPage; i++) {
		uint32_t w; memcpy(&w, page + i, 4);
		if (w != 0x746E6975 && w != 0x6F687375 && w != 0x616F6C66 && w != 0x666C6168) continue;   // uint usho floa half
		for (const auto &l : kLines) {
			const char *from = undo ? l.repl : l.find, *to = undo ? l.find : l.repl;
			const size_t len = strlen(from), have = kPage - i < len ? kPage - i : len;
			if (memcmp(page + i, from, have) || !memcmp(from, to, have)) continue;
			memcpy(page + i, to, have); n++; i += have - 1; break;
		}
	}
	return n;
}

// Swaps every whole line in the page, and the part of a line cut by the page's start or end (each half on its own).
// undo = true puts Apple's original text back, for when macOS checks a page again. Returns the number of places changed.
static inline unsigned patchPage(uint8_t *page, bool undo = false) {
	unsigned n = 0;
	for (size_t e = kMinSuffix; e < kMaxLine; e++) {   // a line that began in the page before ends here
		if (page[e - 1] != (undo ? ' ' : ';')) continue;
		if (undo && page[0] == ' ') break;   // spaces only: could be anything
		for (const auto &l : kLines) {
			const char *from = undo ? l.repl : l.find, *to = undo ? l.find : l.repl;
			const size_t len = strlen(from);
			if (e >= len || memcmp(page, from + len - e, e) || !memcmp(from + len - e, to + len - e, e)) continue;
			memcpy(page, to + len - e, e); n++; e = kMaxLine; break;
		}
	}
	const Anchor &a = undo ? kCorrected : kBroken;
	for (size_t p = a.len - 1; p < kPage; p += a.skip[page[p]]) {
		const size_t at = p + 1 - a.len;
		if (page[p] == static_cast<uint8_t>(a.text[a.len - 1]) && !memcmp(page + at, a.text, a.len))
			n += swapFrom(page, at > 48 ? at - 48 : 0, at, undo);
	}
	return n + swapFrom(page, kPage - kMaxLine, kPage, undo);
}
}
