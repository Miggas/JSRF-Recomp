/* port/host/xbox_memory.cpp -- the Xbox's contiguous (GPU-visible) memory: ordinary memory here. */
#include <xtl.h>

extern "C" void *WINAPI D3D_AllocContiguousMemory(SIZE_T Size, DWORD Alignment) {
	// VirtualAlloc's blocks are 64 KB aligned, more than any alignment the game asks for
	(void)Alignment;
	return VirtualAlloc(NULL, Size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
}

extern "C" void WINAPI D3D_FreeContiguousMemory(void *pMemory) {
	if (pMemory) VirtualFree(pMemory, 0, MEM_RELEASE);
}
