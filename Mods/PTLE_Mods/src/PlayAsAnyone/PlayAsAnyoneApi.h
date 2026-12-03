#pragma once

// PlayAsAnyone's interface for other mods (Multiplayer uses it for its outfits).
//
// Finding it : PlayAsAnyone.dll exports GetPlayAsAnyoneApi(). Look it up in onEnable() (every mod is
// loaded by then) :
//   HMODULE paa = GetModuleHandleA( "PlayAsAnyone.dll" );
//   GetPlayAsAnyoneApiFunc get = paa ? (GetPlayAsAnyoneApiFunc) GetProcAddress( paa, PLAYASANYONE_API_EXPORT ) : 0;
//   const PlayAsAnyoneApi* api = get ? get( PLAYASANYONE_API_VERSION ) : 0;
// TODO : Use Gizmod's own way for mods to find each other, once it has one.
//
// Rules that keep old and new builds working together :
// - Characters are named by their model's asset id (CRC) in every call. The index only walks the list.
// - Within a version, functions are only added at the end of the table, and "size" grows.
//   Check "size" before using a function newer than your build.
// - A function that changes meaning or arguments makes a new version. A version PlayAsAnyone
//   doesn't serve (any more) gets null.

#include <stdint.h>

class EICharacter;


static const int  PLAYASANYONE_API_VERSION = 1;
static const char PLAYASANYONE_API_EXPORT[] = "GetPlayAsAnyoneApi";


struct PaaCharacter
{
	const char* name;       // "Leech".
	uint32_t    modelCRC;   // The character's model (asset id) : how it's named everywhere.
	int         numBones;   // Bones of its skeleton : a pose retargeted onto it has this many.
};

struct PlayAsAnyoneApi
{
	int version;   // The version this table is.
	int size;      // sizeof(PlayAsAnyoneApi) for that build.

	// The characters. The index is only for walking the list (a menu) : keep the model CRC.
	int                 (__cdecl* CharacterCount)();
	const PaaCharacter* (__cdecl* GetCharacter)( int index );
	const PaaCharacter* (__cdecl* FindCharacter)( uint32_t modelCRC );   // Null : not one of ours.

	// Harry. PlayAsAnyone holds the one choice (also saved in its config file, playAs=).
	// It's worn from the next time Harry is created (the next level load).
	// Harry wears a character when his model (EICharacter::m_modelCRC) is that character's.
	uint32_t (__cdecl* HarryCharacter)();                        // The choice. 0 : Harry himself.
	bool     (__cdecl* SetHarryCharacter)( uint32_t modelCRC );  // 0 : back to Harry. False : not a character of ours.

	// Anybody else animated with Harry's skeleton and clips (Multiplayer's puppets) but drawn as one of the characters.
	// The caller sets its model. PlayAsAnyone then retargets its pose onto the character's skeleton and gives its
	// shadow the character's mesh.
	// Dress it again with 0 before it is destroyed. Everybody dressed is forgotten when Harry is created again
	// (a level load) : dressing again each tick is fine.
	bool (__cdecl* DressCharacter)( EICharacter* who, uint32_t modelCRC );   // 0 : undress. False : can't (unknown, skeleton not found).
	void (__cdecl* BeginRender)( EICharacter* who );   // Right before drawing it : poses it, then switches it to the character's skeleton.
	void (__cdecl* EndRender)( EICharacter* who );     // Right after : back to its own skeleton.
};

typedef const PlayAsAnyoneApi* (__cdecl* GetPlayAsAnyoneApiFunc)( int version );
