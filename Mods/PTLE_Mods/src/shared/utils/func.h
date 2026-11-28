#pragma once


// Create a function pointer to a known non-member function.
#define GET_FUNC( addr, rettype, name, ... ) \
	static rettype (*const name)(__VA_ARGS__) = reinterpret_cast<rettype(*)(__VA_ARGS__)>(addr)


// Create a function pointer to a known method (member function).
#define GET_METHOD( addr, rettype, name, ... ) \
	static rettype (__thiscall *const name)(__VA_ARGS__) = reinterpret_cast<rettype(__thiscall *)(__VA_ARGS__)>(addr)


// Make a custom function compatible with the __thiscall convention.
// ---
// The "this" parameter is passed in ECX, which we forward to the custom function as
// a regular stack parameter.
// TODO : This trick requires a register to be clobbered. Make it work with direct ESP manip or
// find a different way.
// Note : Now done with ESP. Clobbering EDI crashed optimized (Release) mods that kept a pointer in it.
#define MAKE_THISCALL_WRAPPER( funcName, funcPtr ) \
	static __declspec(naked) void funcName() { \
		__asm push dword ptr [esp] \
		__asm mov dword ptr [esp + 4], ecx \
		__asm jmp dword ptr funcPtr \
	}
