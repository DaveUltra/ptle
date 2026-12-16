#include "gizmod/Gizmod.h"
#include "gizmod/GizmodPlugin.h"

#include "gizmod/event/LevelLoadedEvent.h"

#include "gizmod/PluginConfig.h"

#include "ptle/EIHarry.h"
#include "ptle/EIBushNinja.h"
#include "ptle/EINPCBeast.h"

#include "ptle/ERCharacter.h"
#include "ptle/types/types.h"

#include "utils/func.h"
#include "injector/injector.hpp"

#include "Characters/CharacterInfo.h"
#include "Characters/Bittenbinder.h"
#include "Characters/BushNinja.h"
#include "Characters/Chief.h"
#include "Characters/Leech.h"
#include "Characters/Micay.h"
#include "Characters/Shaman.h"
#include "Characters/Spinja.h"
#include "MoreMath.h"

#include "PlayAsAnyone.h"
#include "PlayAsAnyoneApi.h"

#include <Windows.h>

#include <fstream>
#include <map>
#include <vector>


GET_METHOD( 0x621120, EResource*, LoadAsset, void*, uint32_t, void*, void* );


CharacterInfo* bittenbinder = new CharacterBittenbinder();
CharacterInfo* bushninja = new CharacterBushNinja();
CharacterInfo* chief = new CharacterChief();
CharacterInfo* leech = new CharacterLeech();
CharacterInfo* micay = new CharacterMicay();
CharacterInfo* shaman = new CharacterShaman();
CharacterInfo* spinja = new CharacterSpinja();

ERCharacter* harryCharacter = 0;

static std::vector<EIBeast*> disguisedBeasts;

static std::map<uint32_t, CharacterInfo*> beastDisguises;



// ------------------------------------------------------------------------------------------------
// The characters one can play as.
// ------------------------------------------------------------------------------------------------

struct PlayableCharacter
{
	const char*    configName;   // In the config file (playAs=).
	CharacterInfo* info;
	PaaCharacter   desc;         // What the API gives out (filled in onEnable).
	ERCharacter*   skeleton;     // Loaded when first needed.
};

static PlayableCharacter playables[] = {
	{ "bittenbinder", bittenbinder, { "Bittenbinder" } },
	{ "bushninja",    bushninja,    { "Bush Ninja" } },
	{ "chief",        chief,        { "Chief" } },
	{ "leech",        leech,        { "Leech" } },
	{ "micay",        micay,        { "Micay" } },
	{ "shaman",       shaman,       { "Shaman" } },
	{ "spinja",       spinja,       { "Spinja" } },
};
static const int NUM_PLAYABLES = sizeof(playables) / sizeof(playables[0]);

// The one choice for Harry (0 : himself). Worn from the next time Harry is created.
static PlayableCharacter* harryChoice = 0;

// Others drawn as a character (other mods' characters, e.g. Multiplayer's puppets).
struct DressedCharacter
{
	PlayableCharacter* wears;
	ERCharacter*       ownSkeleton;   // While it renders (0 : not rendering).
};
static std::map<EICharacter*, DressedCharacter> dressed;


static PlayableCharacter* findPlayable( uint32_t modelCRC )
{
	for ( int i = 0; i < NUM_PLAYABLES; i++ ) {
		if ( playables[i].info->m_modelCRC == modelCRC ) {
			return &playables[i];
		}
	}
	return 0;
}

static ERCharacter* loadSkeleton( PlayableCharacter* c )
{
	if ( !c->skeleton ) {
		c->skeleton = c->info->loadCharacter();
		Gizmod::getInstance()->getLogger()->log_printf( "%s's skeleton : %s.\n", c->desc.name, c->skeleton ? "loaded" : "NOT FOUND" );
	}
	return c->skeleton;
}

// The character Harry wears now : the one his model is (0 : none).
static PlayableCharacter* harryWears()
{
	EIHarry* harry = Gizmod::getHarry();
	if ( !harry ) {
		return 0;
	}

	PlayableCharacter* c = findPlayable( harry->m_modelCRC );
	return (c && c->skeleton) ? c : 0;
}

// The character an anim controller's owner wears (Harry or a dressed character), and its owner.
static PlayableCharacter* characterOf( EAnimController* anim, EICharacter** owner )
{
	EIHarry* harry = Gizmod::getHarry();
	if ( harry && anim == &harry->m_animController ) {
		*owner = harry;
		return harryWears();
	}

	for ( auto& pair : dressed ) {
		if ( anim == &pair.first->m_animController ) {
			*owner = pair.first;
			return pair.second.wears;
		}
	}

	*owner = 0;
	return 0;
}

static void playAsCharacter( const std::string& name )
{
	harryChoice = 0;
	for ( int i = 0; i < NUM_PLAYABLES; i++ ) {
		if ( name == playables[i].configName ) {
			harryChoice = &playables[i];
		}
	}
}

// Note : The config file is rewritten with the new playAs= line, the rest kept as it is.
static void saveChoice()
{
	std::wstring dir  = Gizmod::getThisPlugin()->getConfigDirectory();
	std::wstring path = dir + L"/config.ini";
	std::vector<std::string> lines;

	std::ifstream is( path );
	std::string line;
	while ( std::getline(is, line) ) {
		if ( line.compare( 0, 7, "playAs=" ) != 0 ) {
			lines.push_back( line );
		}
	}
	is.close();

	lines.push_back( std::string("playAs=") + (harryChoice ? harryChoice->configName : "harry") );

	CreateDirectoryW( dir.c_str(), 0 );
	std::ofstream os( path, std::ios::trunc );
	for ( const std::string& l : lines ) {
		os << l << "\n";
	}
	if ( !os.good() ) {
		Gizmod::getInstance()->getLogger()->log( "Couldn't save the character in the config file.\n" );
	}
}


static CharacterInfo* getBeastDefaultCharacter( uint32_t vtable, int variant )
{
	//static CharacterInfo* natives[] = { native, renegade };
	static CharacterInfo* npcs[] = { bittenbinder, chief, leech, micay };

	switch (vtable)
	{
	case 0x86D1D8: return bushninja;
	case 0x898C20: return spinja;

	case 0x88B868:
		return npcs[variant];

	default: return 0;
	}
}



// ------------------------------------------------------------------------------------------------
// Hooks.
// ------------------------------------------------------------------------------------------------

GET_METHOD( 0x61B860, void, EAnimController_ComputeModelPose, EAnimController*, Matrix4f* );
static void __stdcall _EAnimController_ComputeModelPose_Custom( EAnimController* self, Matrix4f* root )
{
	// Harry, or a dressed character : Harry to character mapping.
	EICharacter* owner = 0;
	PlayableCharacter* wears = characterOf( self, &owner );
	if ( owner ) {
		if ( wears ) {
			wears->info->computeHarryPose( self, root, wears->skeleton );
		}
		else {
			EAnimController_ComputeModelPose( self, root );
		}
		return;
	}

	for ( EIBeast* b : disguisedBeasts ) {
		if ( self == &b->m_animController ) {
			owner = b;
			break;
		}
	}

	// Unrecognized anim controller.
	if ( !owner ) {
		EAnimController_ComputeModelPose(self, root);
		return;
	}

	// Character to Harry mapping.
	uint32_t vtable = *((uint32_t*) owner);
	CharacterInfo* chA = getBeastDefaultCharacter( vtable, 0 );
	CharacterInfo* chB = beastDisguises[vtable];
	if ( !chA ) {
		EAnimController_ComputeModelPose( self, root );
		return;
	}

	Transform* origPose = (Transform*) malloc( chA->m_numBones * sizeof(Transform) );
	Transform* buf = (Transform*) 0x917940;
	const int* map = chA->m_inverseBonesMap;

	memcpy( origPose, buf, chA->m_numBones * sizeof(Transform) );

	for ( int i = 0; i < NUM_HARRY_BONES; i++ ) {
		int mappedID = map[i];
		if (mappedID == -1) {
			IdentityTransform( &buf[i] );
		}
		else {
			memcpy( &buf[i], &origPose[mappedID], sizeof(Transform) );
		}
	}

	if ( chB ) {

	}

	//chb->postProcessPose( buf, origPose );

	free( origPose );

	ERCharacter* originalCharacter = self->m_characterResource;
	self->m_characterResource = harryCharacter;
	EAnimController_ComputeModelPose( self, root );
	self->m_characterResource = originalCharacter;
}
MAKE_THISCALL_WRAPPER( EAnimController_ComputeModelPose_Custom, _EAnimController_ComputeModelPose_Custom );


GET_METHOD( 0x61A970, void, EAnimController_ComputeFinalPose, EAnimController*, Matrix4f*, uint32_t );
static void __stdcall _EAnimController_ComputeFinalPose_Custom( EAnimController* self, Matrix4f* root, uint32_t flags )
{
	EAnimController_ComputeFinalPose( self, root, flags );
}
MAKE_THISCALL_WRAPPER( EAnimController_ComputeFinalPose_Custom, _EAnimController_ComputeFinalPose_Custom );


// Before drawing a character : posed with Harry's skeleton first (so it gets retargeted), then drawn with its own.
static ERCharacter* beginCharacterRender( EICharacter* who, PlayableCharacter* wears )
{
	CharacterInfo::poseWithOwnSkeleton( who );

	if ( who->m_model ) {
		CharacterInfo::fixModel( who->m_model, wears->skeleton );
	}

	ERCharacter* own = who->m_animController.m_characterResource;
	who->m_animController.m_characterResource = wears->skeleton;
	return own;
}


GET_METHOD( 0x60F770, void, EICharacter_SetModel, EICharacter*, uint32_t );
GET_METHOD( 0x4B42E0, void, EIHarry_Render, EIHarry*, void*, uint32_t );
static void __stdcall _EIHarry_Render_Custom( EIHarry* self, void* renderPtr, uint32_t flags )
{
	PlayableCharacter* wears = harryWears();
	if ( !wears ) {
		EIHarry_Render( self, renderPtr, flags );
		return;
	}

	ERCharacter* originalCharacter = beginCharacterRender( self, wears );

	EIHarry_Render( self, renderPtr, flags );

	self->m_animController.m_characterResource = originalCharacter;
}
MAKE_THISCALL_WRAPPER( EIHarry_Render_Custom, _EIHarry_Render_Custom );


// A character's shadow is drawn with Harry's model, which doesn't match the character's skeleton.
// Draw the character's model instead.
GET_METHOD( 0x61E150, void, EAnimController_DrawSkinned, EAnimController*, void*, void*, Matrix4f*, uint32_t );
static void __stdcall _ShadowCaster_Custom( EAnimController* self, void* context, void* model, Matrix4f* root, uint32_t flags )
{
	EICharacter* owner = 0;
	if ( characterOf( self, &owner ) && owner->m_model ) {
		model = owner->m_model;
	}

	EAnimController_DrawSkinned( self, context, model, root, flags );
}
MAKE_THISCALL_WRAPPER( ShadowCaster_Custom, _ShadowCaster_Custom );


GET_METHOD( 0x41C6A0, void, EIBeast_Render, EIBeast*, void*, uint32_t );
static void __stdcall _EIBeast_Render_Custom( EIBeast* self, void* renderPtr, uint32_t flags )
{
	if ( std::find(disguisedBeasts.begin(), disguisedBeasts.end(), self) != disguisedBeasts.end() ) {
		uint32_t vtable = *((uint32_t*) self);
		CharacterInfo* disguise = beastDisguises[vtable];

		EICharacter_SetModel( self, disguise ? disguise->m_modelCRC : 0xC9252A08 );
	}

	EIBeast_Render( self, renderPtr, flags );
}
MAKE_THISCALL_WRAPPER( EIBeast_Render_Custom, _EIBeast_Render_Custom );


GET_METHOD( 0x60F380, void, EICharacter_Init, EICharacter* );
static void __stdcall _EICharacter_Init_Custom( EICharacter* self )
{
	// Load characters.
	if ( !harryCharacter ) {
		void* archiveCharacters = (void*) 0x91EB78;

		harryCharacter = (ERCharacter*) LoadAsset( archiveCharacters, 0x780BF795, 0, 0 );
	}

	EICharacter_Init( self );

	// Set model override.
	if ( self == Gizmod::getHarry() ) {
		// A new Harry : a new level, and the characters dressed in the old one are gone.
		dressed.clear();

		if ( harryChoice && loadSkeleton( harryChoice ) ) {
			EICharacter_SetModel( self, harryChoice->info->m_modelCRC );
		}
	}
	else {
		if ( std::find(disguisedBeasts.begin(), disguisedBeasts.end(), self) != disguisedBeasts.end() ) {
			uint32_t vtable = *((uint32_t*) self);
			CharacterInfo* disguise = beastDisguises[vtable];

			EICharacter_SetModel( self, disguise ? disguise->m_modelCRC : 0xC9252A08 );
		}
	}
}
MAKE_THISCALL_WRAPPER( EICharacter_Init_Custom, _EICharacter_Init_Custom );


static const uint32_t computeFinalPos_calls[] = {
	/* beast */           0x413AC0, 0x41DC63, 0x41ED36,
	/* bush ninja */      0x428D7C, 0x42927A,
	/* crocs */           0x437284, 0x437FFC, 0x4389F1, 0x43AB03, 0x43ABEA,
	/* evil harry mm */   0x478954,
	/* evil harry p */    0x47AF9A, 0x47B0EA, 0x47B732, 0x47B832, 0x47B932,
	/* evil harry s */    0x480A0A, 0x482378,
	/* eyeballs */        0x485603,
	/* games native picks */ 0x492FD2,
	/* mole */            0x521EE8,
	/* native */          0x524AA1,
	/* ninja bush (unsure) */ 0x527570,
	/* plant nox */       0x545D68, 0x5460CC,
	/* player beast */    0x549A1C,
	/* player monkey */   0x54CE40,
	/* player scorpion */ 0x550858,
	/* pusca */           0x561454, 0x5618AA, 0x561940, 0x561A54, 0x561D04,
	/* pusca minion */    0x562F9F,
	/* scorpion */        0x579ADC,
	/* shaman */          0x581577,
	/* spinja */          0x58ADD4, 0x58AFCA, 0x58BBB1,
	/* st clair */        0x58D59B,
	/* supai */           0x58F688, 0x58F6E0, 0x58FE0D, 0x5920CB, 0x592257, 0x59295B, 0x592A27,
	/* swing monkey */    0x594396, 0x594590, 0x594650,
	/* tuco tuco */       0x598AC3,
	/* yoyo monkey */     0x5EE0C6, 0x5EE2C0, 0x5EE380,
	/* character (general) */ 0x60FAA3, 0x6129E0,
};


// Harry, and anybody dressed as a character. Installed the first time a character is needed,
// so that nothing changes for those who never pick one.
static void installCharacterHooks()
{
	static bool installed = false;
	if ( installed ) {
		return;
	}
	installed = true;

	// Skeleton mapping.
	injector::WriteMemory( 0x8A5888, EAnimController_ComputeModelPose_Custom );

	// Character init (harry).
	injector::MakeCALL( 0x4ADC7C, EICharacter_Init_Custom );

	// Superclass Harry render.
	injector::WriteMemory( 0x87D334, EIHarry_Render_Custom );

	// Shadows.
	injector::MakeCALL( 0x57FE33, ShadowCaster_Custom );
}

// Enemies drawn as Harry : only when a character is picked in the config file, as the game starts.
static void installBeastHooks()
{
	// Harry's appearance.
	//injector::WriteMemory( 0x4ADBDF, playerDisguise->m_modelCRC );
	//injector::WriteMemory( 0x4ADBEF, playerDisguise->m_characterCRC );

	// Evil Harry.
	/*
	injector::WriteMemory( 0x478647, playerDisguise->m_modelCRC );      // Monkey Temple
	injector::WriteMemory( 0x478654, playerDisguise->m_characterCRC );  //
	injector::WriteMemory( 0x4807A6, playerDisguise->m_modelCRC );      // Scorpion Temple
	injector::WriteMemory( 0x4807B3, playerDisguise->m_characterCRC );  //
	injector::WriteMemory( 0x47A9D2, playerDisguise->m_modelCRC );      // Penguin Temple
	injector::WriteMemory( 0x47A9E3, playerDisguise->m_characterCRC );  //
	*/

	injector::MakeCALL( 0x428D7C, EAnimController_ComputeFinalPose_Custom );
	injector::MakeCALL( 0x42927A, EAnimController_ComputeFinalPose_Custom );

	// Patching relevant EAnimController calls.
	injector::MakeCALL( 0x4B42B1, EAnimController_ComputeFinalPose_Custom );
	injector::MakeCALL( 0x60FAA3, EAnimController_ComputeFinalPose_Custom );
	injector::MakeCALL( 0x6129E0, EAnimController_ComputeFinalPose_Custom );
	injector::MakeCALL( 0x61E166, EAnimController_ComputeFinalPose_Custom );

	// Character init (beast).
	injector::MakeCALL( 0x41372A, EICharacter_Init_Custom );

	// Superclass beast render.
	for ( const auto& pair : beastDisguises ) {
		uint32_t vtable = pair.first;
		injector::WriteMemory( vtable + 0x34, EIBeast_Render_Custom );
	}

	// Nuke a few EICharacter::SetModel() calls.
	injector::MakeRangedNOP( 0x41C7D9, 0x41C7E2 );
	injector::MakeRangedNOP( 0x41C7B1, 0x41C7BA );

	//injector::MakeRangedNOP( 0x60FA8F, 0x60FAA8 );
}



// ------------------------------------------------------------------------------------------------
// The API (see PlayAsAnyoneApi.h).
// ------------------------------------------------------------------------------------------------

static int __cdecl api_CharacterCount()
{
	return NUM_PLAYABLES;
}

static const PaaCharacter* __cdecl api_GetCharacter( int index )
{
	return (index >= 0 && index < NUM_PLAYABLES) ? &playables[index].desc : 0;
}

static const PaaCharacter* __cdecl api_FindCharacter( uint32_t modelCRC )
{
	PlayableCharacter* c = findPlayable( modelCRC );
	return c ? &c->desc : 0;
}

static uint32_t __cdecl api_HarryCharacter()
{
	return harryChoice ? harryChoice->info->m_modelCRC : 0;
}

static bool __cdecl api_SetHarryCharacter( uint32_t modelCRC )
{
	PlayableCharacter* c = 0;
	if ( modelCRC ) {
		c = findPlayable( modelCRC );
		if ( !c ) {
			return false;
		}
	}

	if ( c != harryChoice ) {
		harryChoice = c;
		saveChoice();
		Gizmod::getInstance()->getLogger()->log_printf( "Selected character : %s (from the next level load)\n", c ? c->configName : "harry" );
	}

	if ( c ) {
		installCharacterHooks();
	}
	return true;
}

static bool __cdecl api_DressCharacter( EICharacter* who, uint32_t modelCRC )
{
	if ( !who ) {
		return false;
	}

	PlayableCharacter* c = modelCRC ? findPlayable( modelCRC ) : 0;
	if ( !c || !loadSkeleton( c ) ) {
		dressed.erase( who );
		return modelCRC == 0;
	}

	installCharacterHooks();
	dressed[who].wears = c;   // (Kept as it is if it's already dressed : it may be rendering.)
	return true;
}

static void __cdecl api_BeginRender( EICharacter* who )
{
	auto it = dressed.find( who );
	if ( it == dressed.end() || it->second.ownSkeleton ) {
		return;
	}

	it->second.ownSkeleton = beginCharacterRender( who, it->second.wears );
}

static void __cdecl api_EndRender( EICharacter* who )
{
	auto it = dressed.find( who );
	if ( it == dressed.end() || !it->second.ownSkeleton ) {
		return;
	}

	who->m_animController.m_characterResource = it->second.ownSkeleton;
	it->second.ownSkeleton = 0;
}

static const PlayAsAnyoneApi api = {
	1,
	sizeof(PlayAsAnyoneApi),
	api_CharacterCount,
	api_GetCharacter,
	api_FindCharacter,
	api_HarryCharacter,
	api_SetHarryCharacter,
	api_DressCharacter,
	api_BeginRender,
	api_EndRender,
};

extern "C" __declspec(dllexport) const PlayAsAnyoneApi* __cdecl GetPlayAsAnyoneApi( int version )
{
	// Version 1 is the only one so far.
	if ( version != 1 ) {
		return 0;
	}
	return &api;
}



class PlayAsAnyonePlugin : public GizmodPlugin, public ILevelLoadedListener
{
public:

	virtual const char* getSystemName() const override { return "PlayAsAnyone"; }
	virtual const char* getDisplayName() const override { return "Play As Anyone"; }

	virtual void onLevelLoaded( LevelLoadedEvent& event ) override
	{
		disguisedBeasts.clear();

		std::vector<EIBeast*> allBeasts;
		Gizmod::getInstance()->getWorld()->getEntitiesOfType<EIBeast>( allBeasts );
		for ( EIBeast* b : allBeasts ) {
			uint32_t vtable = *((uint32_t*) b);

			if ( beastDisguises.find(vtable) != beastDisguises.end() ) {
				disguisedBeasts.push_back(b);
			}
		}
	}

	virtual void onEnable() override
	{
		register_types();

		PluginConfig config;
		std::string charName = "harry";

		for ( int i = 0; i < NUM_PLAYABLES; i++ ) {
			playables[i].desc.modelCRC = playables[i].info->m_modelCRC;
			playables[i].desc.numBones = playables[i].info->m_numBones;
		}

		if ( config.parseDefaultConfigFile() ) {
			charName = config.getOptionString( "playAs", charName );
			playAsCharacter( charName );
		}

		if ( harryChoice ) {
			Gizmod::getInstance()->getEventListener()->registerEvent<LevelLoadedEvent>( this );

			beastDisguises.emplace( 0x86D1D8, (CharacterInfo*) 0 );
			beastDisguises.emplace( 0x898C20, (CharacterInfo*) 0 );

			installCharacterHooks();
			installBeastHooks();

			Gizmod::getInstance()->getLogger()->log_printf( "Selected character : %s\n", charName.c_str() );
		}
		else {
			Gizmod::getInstance()->getLogger()->log( "No character selected.\n" );
		}
	}
};


DECLARE_PLUGIN( PlayAsAnyonePlugin );
