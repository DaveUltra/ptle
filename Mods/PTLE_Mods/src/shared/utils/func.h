#pragma once


// Create a function pointer to a known non-member function.
#define GET_FUNC( addr, rettype, name, ... ) \
	static rettype (*name)(__VA_ARGS__) = reinterpret_cast<rettype(*)(__VA_ARGS__)>(addr)


// Create a function pointer to a known method (member function).
#define GET_METHOD( addr, rettype, name, ... ) \
	static rettype (__thiscall *const name)(__VA_ARGS__) = reinterpret_cast<rettype(__thiscall *)(__VA_ARGS__)>(addr)


// Make a custom function compatible with the __thiscall convention.
// ---
// The "this" parameter is passed in ECX, which we forward to the custom function as
// a regular stack parameter.
// The return address is pushed again and its old slot gets "this", on the stack only. It used
// to go through EDI, which callers expect kept : one that doesn't save it itself passed the
// garbage on to its own caller, and an optimized mod that kept a pointer in EDI read garbage.
#define MAKE_THISCALL_WRAPPER( funcName, funcPtr ) \
	static __declspec(naked) void funcName() { \
		__asm push dword ptr [esp] \
		__asm mov dword ptr [esp + 4], ecx \
		__asm jmp dword ptr funcPtr \
	}
