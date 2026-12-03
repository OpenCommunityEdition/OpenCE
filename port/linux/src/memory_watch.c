/*
MEMORY_WATCH.C

Write tracking for guest memory that the renderer caches.

Every path that writes into the Xbox contiguous window (Direct3D locks, file
reads, checkpoint restores, texture rebuilds, tag/BSP loads, allocations and
frees) notifies this module directly via memory_watch_prepare_write() or
memory_watch_forget().

Each 4 KB page holds one atomic 64-bit word: bit 0 indicates whether the
renderer has watched the page, and bits 1..63 hold its monotonic 63-bit write
generation. No OS page protection, fault handlers, or page hashing are used;
this single unit is shared by the Linux, Windows, Android, and Web builds.
*/

#include "platform.h"

#include <stdint.h>

#define WATCH_PAGE_SIZE 0x1000UL
#define WATCH_PAGE_COUNT (PLATFORM_CONTIGUOUS_SIZE / WATCH_PAGE_SIZE)
#define WATCH_GENERATION_MASK (UINT64_MAX >> 1)

/* Bit 0: page is watched by the renderer; bits 1..63: monotonic 63-bit write
generation. memory_watch_protect() sets bit 0, memory_watch_prepare_write()
advances the generation while keeping bit 0 set (so concurrent uploads can
never cache a page whose watched bit was cleared mid-flight), and
memory_watch_forget() clears bit 0 and advances the generation when a range is
allocated, freed, reprotected, wiped, or marked volatile.

published_serial is incremented ONLY AFTER a multi-page update loop finishes
writing all page_state[] entries, so a reader that observes a given serial via
memory_watch_serial() is guaranteed to see all page generations published at
or before that serial. */
static __attribute__((aligned(8))) uint64_t page_state[WATCH_PAGE_COUNT];
static uint64_t current_generation = 1;
static uint64_t published_serial = 1;

static uint64_t next_generation(void)
{
	uint64_t generation = __atomic_add_fetch(&current_generation, 1u, __ATOMIC_SEQ_CST) & WATCH_GENERATION_MASK;

	if (!generation)
		generation = __atomic_add_fetch(&current_generation, 1u, __ATOMIC_SEQ_CST) & WATCH_GENERATION_MASK;
	return generation;
}

static BOOL watch_pages(uint64_t address, unsigned long size, unsigned long *first, unsigned long *last)
{
	uint64_t start = address;
	uint64_t end = start + (uint64_t)size;
	uint64_t window_base = (uint64_t)PLATFORM_CONTIGUOUS_BASE;
	uint64_t window_end = window_base + (uint64_t)PLATFORM_CONTIGUOUS_SIZE;

	if (!size)
		return FALSE;
	if (end < start)
		end = window_end;
	if (end <= window_base || start >= window_end)
		return FALSE;
	if (start < window_base)
		start = window_base;
	if (end > window_end)
		end = window_end;
	*first = (unsigned long)((start - window_base) / WATCH_PAGE_SIZE);
	*last = (unsigned long)((end - 1 - window_base) / WATCH_PAGE_SIZE);
	return TRUE;
}

void memory_watch_protect(unsigned long address, unsigned long size)
{
	unsigned long first, last, page;

	if (!watch_pages(address, size, &first, &last))
		return;
	for (page = first; page <= last; page++)
	{
		if ((__atomic_load_n(&page_state[page], __ATOMIC_RELAXED) & 1u) == 0)
			__atomic_fetch_or(&page_state[page], 1u, __ATOMIC_SEQ_CST);
	}
	/* (Dekker ordering with memory_watch_prepare_write(): ensures any
	concurrent writer either observes bit 0 set and bumps the generation, or
	completed its writes before our subsequent memory_watch_generation() and
	upload reads) */
	__atomic_thread_fence(__ATOMIC_SEQ_CST);
}

unsigned long long memory_watch_generation(unsigned long address, unsigned long size)
{
	unsigned long first, last, page;
	uint64_t newest = 0;

	if (!watch_pages(address, size, &first, &last))
		return 0;
	for (page = first; page <= last; page++)
	{
		uint64_t generation = __atomic_load_n(&page_state[page], __ATOMIC_ACQUIRE) >> 1;

		if (generation > newest)
			newest = generation;
	}
	return newest;
}

unsigned long long memory_watch_serial(void)
{
	return __atomic_load_n(&published_serial, __ATOMIC_ACQUIRE);
}

void memory_watch_prepare_write(void *address, unsigned long size)
{
	unsigned long first, last, page;
	uint64_t generation = 0;

	if (!watch_pages((uint64_t)(uintptr_t)address, size, &first, &last))
		return;
	/* (order preceding writes, e.g. async file reads, before checking watched bits) */
	__atomic_thread_fence(__ATOMIC_SEQ_CST);
	for (page = first; page <= last; page++)
	{
		uint64_t current = __atomic_load_n(&page_state[page], __ATOMIC_RELAXED);

		if ((current & 1u) == 0)
			continue;
		if (!generation)
			generation = next_generation();
		for (;;)
		{
			if ((current & 1u) == 0)
				break;
			if ((current >> 1) >= generation)
				generation = next_generation();
			if (__atomic_compare_exchange_n(&page_state[page], &current, (generation << 1) | 1u, 0,
				__ATOMIC_SEQ_CST, __ATOMIC_RELAXED))
				break;
		}
	}
	/* (publish serial only after all affected pages have been updated) */
	if (generation)
		__atomic_add_fetch(&published_serial, 1u, __ATOMIC_SEQ_CST);
}

void memory_watch_forget(void *address, unsigned long size)
{
	unsigned long first, last, page;
	uint64_t generation;

	if (!watch_pages((uint64_t)(uintptr_t)address, size, &first, &last))
		return;
	generation = next_generation();
	for (page = first; page <= last; page++)
	{
		uint64_t current = __atomic_load_n(&page_state[page], __ATOMIC_RELAXED);

		for (;;)
		{
			if ((current >> 1) >= generation)
				generation = next_generation();
			if (__atomic_compare_exchange_n(&page_state[page], &current, generation << 1, 0,
				__ATOMIC_SEQ_CST, __ATOMIC_RELAXED))
				break;
		}
	}
	/* (publish serial only after all affected pages have been updated) */
	__atomic_add_fetch(&published_serial, 1u, __ATOMIC_SEQ_CST);
}
