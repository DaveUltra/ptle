#include "CharacterInfo.h"

#include "PlayAsAnyone.h"
#include "MoreMath.h"

#include "ptle/EAnimController.h"
#include "ptle/EICharacter.h"
#include "ptle/ERCharacter.h"

#include "utils/func.h"

#include <stdlib.h>
#include <string.h>


GET_METHOD( 0x621120, EResource*, LoadAsset, void*, uint32_t, void*, void* );
GET_METHOD( 0x61B860, void, EAnimController_ComputeModelPose, EAnimController*, Matrix4f* );
GET_METHOD( 0x61A970, void, EAnimController_ComputeFinalPose, EAnimController*, Matrix4f*, uint32_t );


int CharacterInfo::findCharBoneID(int harryBoneID) const
{
	for ( int i = 0; i < m_numBones; i++ ) {
		if ( m_bonesMap[i] == harryBoneID ) {
			return i;
		}
	}
	return -1;
}

void CharacterInfo::calcInversePose()
{
	int* map = (int*) malloc( NUM_HARRY_BONES * sizeof(int) );
	for ( int i = 0; i < NUM_HARRY_BONES; i++ ) {
		map[i] = findCharBoneID(i);
	}

	m_inverseBonesMap = map;
}

ERCharacter* CharacterInfo::loadCharacter() const
{
	void* archiveCharacters = (void*) 0x91EB78;
	return (ERCharacter*) LoadAsset( archiveCharacters, m_characterCRC, 0, 0 );
}

void CharacterInfo::computeHarryPose( EAnimController* anim, Matrix4f* root, ERCharacter* character ) const
{
	// Not posed with Harry's skeleton, fall back to the old mapping.
	if ( anim->m_characterResource == character ) {
		mapLocalPose( anim, root, character );
		return;
	}

	EAnimController_ComputeModelPose( anim, root );
	retargetPose( anim->m_pose, character );
}

// Note : The Transform buffer (0x917940) holds each bone's local rotation, not an offset from its rest pose.
// Copying those onto bones that rest at a different angle bends them (Micay leaned back when crouching),
// so retargeting is done on the final pose instead.
// Pose matrices are skinning matrices (rest pose to posed), for row vectors : translation is in the last row.
void CharacterInfo::retargetPose( Matrix4f* pose, const ERCharacter* character ) const
{
	static Matrix4f harryPose[NUM_HARRY_BONES];
	static float rot[NUM_HARRY_BONES][3][3];
	static float joint[NUM_HARRY_BONES][3];

	const CharacterBoneInfo* bones = character->m_bones.m_data;
	int numBones = character->m_bones.m_size;
	if ( numBones > NUM_HARRY_BONES ) {
		numBones = NUM_HARRY_BONES;
	}

	memcpy( harryPose, pose, sizeof(harryPose) );

	for ( int i = 0; i < numBones; i++ ) {
		const CharacterBoneInfo& bone = bones[i];
		const Vector3f& rest = bone.m_translation;

		int harryBoneID = (i < m_numBones) ? m_bonesMap[i] : -1;
		int parentID = bone.m_parentBoneIndex;
		if ( parentID >= i ) {
			parentID = -1;
		}

		// Rotation : Harry's bone, otherwise the parent's.
		if ( harryBoneID >= 0 && harryBoneID < NUM_HARRY_BONES ) {
			for ( int r = 0; r < 3; r++ ) {
				for ( int c = 0; c < 3; c++ ) {
					rot[i][r][c] = harryPose[harryBoneID].data[r][c];
				}
			}
		}
		else if ( parentID >= 0 ) {
			memcpy( rot[i], rot[parentID], sizeof(rot[i]) );
		}
		else {
			for ( int r = 0; r < 3; r++ ) {
				for ( int c = 0; c < 3; c++ ) {
					rot[i][r][c] = (r == c) ? 1.0F : 0.0F;
				}
			}
		}

		// Joint position.
		if ( parentID < 0 || (harryBoneID >= 0 && harryBoneID <= 2) ) {
			// Root bones and pelvis : wherever Harry's bone puts them.
			const Matrix4f& m = harryPose[harryBoneID >= 0 ? harryBoneID : 0];
			for ( int c = 0; c < 3; c++ ) {
				joint[i][c] = rest.x * m.data[0][c] + rest.y * m.data[1][c] + rest.z * m.data[2][c] + m.data[3][c];
			}
		}
		else {
			// Others : parent's joint, plus the rest offset rotated by the parent.
			const Vector3f& parentRest = bones[parentID].m_translation;
			float dx = rest.x - parentRest.x;
			float dy = rest.y - parentRest.y;
			float dz = rest.z - parentRest.z;
			for ( int c = 0; c < 3; c++ ) {
				joint[i][c] = joint[parentID][c] + dx * rot[parentID][0][c] + dy * rot[parentID][1][c] + dz * rot[parentID][2][c];
			}
		}

		// Skinning matrix : rest point p goes to (p * rot) + (joint - rest * rot).
		Matrix4f& out = pose[i];
		for ( int r = 0; r < 3; r++ ) {
			for ( int c = 0; c < 3; c++ ) {
				out.data[r][c] = rot[i][r][c];
			}
			out.data[r][3] = 0.0F;
		}
		for ( int c = 0; c < 3; c++ ) {
			out.data[3][c] = joint[i][c] - (rest.x * rot[i][0][c] + rest.y * rot[i][1][c] + rest.z * rot[i][2][c]);
		}
		out.data[3][3] = 1.0F;
	}

	// Bones past the character's keep Harry's pose.
}

void CharacterInfo::poseWithOwnSkeleton( EICharacter* c )
{
	uint32_t frame = *((uint32_t*) 0x91779C);
	EAnimController_ComputeFinalPose( &c->m_animController, &c->m_transformMatrix, frame );
}

// Note : Character meshes are drawn in chunks, each using up to 4 bones. Each chunk is a command list :
// - 0x0C (2 dwords) : palette entry, the bone's matrix slot (0x91AA40 + 64 * boneID).
// - 0x12 (2 dwords) : unknown.
// - 0x28 (12 dwords) : draws the chunk.
// Model +0x14 holds the parts (16 bytes each : items, item count), items are 0x24 bytes (+0x04 geometry, +0x0C chunk count),
// and the geometry holds the command list at +0x1C.
// Two of Bittenbinder's face chunks have vertices weighted to his pelvis. Harry's animations move his head away from
// his hips, which stretched those into a black spike.
int CharacterInfo::fixModel( void* model, const ERCharacter* character )
{
	if ( !model ) {
		return 0;
	}

	int headID = -1;
	int pelvisID = -1;
	for ( int i = 0; i < (int) character->m_bones.m_size; i++ ) {
		const char* name = character->m_bones.m_data[i].m_name;
		if ( !name ) continue;

		if ( strcmp( name, "Bip01 Head" ) == 0 )   headID = i;
		if ( strcmp( name, "Bip01 Pelvis" ) == 0 ) pelvisID = i;
	}
	if ( headID < 0 || pelvisID < 0 ) {
		return 0;
	}

	uint32_t headSlot   = 0x91AA40 + headID * 64;
	uint32_t pelvisSlot = 0x91AA40 + pelvisID * 64;

	int numChanged = 0;
	uint32_t* parts = *((uint32_t**) ((uint8_t*) model + 0x14));
	int numParts    = *((int*) ((uint8_t*) model + 0x18));

	for ( int p = 0; parts && p < numParts; p++ ) {
		uint32_t* items = (uint32_t*) parts[p * 4];
		int numItems    = parts[p * 4 + 1];

		for ( int it = 0; items && it < numItems; it++ ) {
			uint32_t* item     = &items[it * 9];
			uint32_t* geometry = (uint32_t*) item[1];
			if ( !geometry ) continue;

			uint32_t* cmd = (uint32_t*) geometry[0x1C / 4];
			int numChunks = item[3];

			uint32_t* palette[4];
			int paletteSize = 0;
			int chunk = 0;

			// (Capped, in case the list doesn't end where expected.)
			for ( int guard = 0; cmd && chunk < numChunks && guard < 100000; guard++ ) {
				uint8_t op = (uint8_t) *cmd;

				if ( op == 0x0C ) {
					if ( paletteSize < 4 ) {
						palette[paletteSize++] = cmd + 1;
					}
					cmd += 2;
				}
				else if ( op == 0x12 ) {
					cmd += 2;
				}
				else if ( op == 0x28 ) {
					bool usesHead = false;
					for ( int k = 0; k < paletteSize; k++ ) {
						if ( *palette[k] == headSlot ) usesHead = true;
					}

					if ( usesHead ) {
						for ( int k = 0; k < paletteSize; k++ ) {
							if ( *palette[k] == pelvisSlot ) {
								*palette[k] = headSlot;
								numChanged++;
							}
						}
					}

					paletteSize = 0;
					chunk++;
					cmd += 12;
				}
				else {
					// Unknown command, leave the rest alone.
					break;
				}
			}
		}
	}

	return numChanged;
}

void CharacterInfo::mapLocalPose( EAnimController* anim, Matrix4f* root, ERCharacter* character ) const
{
	Transform* origPose = (Transform*) malloc( NUM_HARRY_BONES * sizeof(Transform) );
	Matrix4f*  origModelPose = (Matrix4f*) malloc( NUM_HARRY_BONES * sizeof(Matrix4f) );
	Transform* buf = (Transform*) 0x917940;
	const int* map = m_bonesMap;

	EAnimController_ComputeModelPose( anim, root );

	memcpy( origPose, buf, NUM_HARRY_BONES * sizeof(Transform) );
	memcpy( origModelPose, anim->m_pose, NUM_HARRY_BONES * sizeof(Matrix4f) );

	for ( int i = 0; i < m_numBones; i++ ) {
		int mappedID = map[i];
		if (mappedID == -1) {
			IdentityTransform( &buf[i] );
		}
		else {
			memcpy( &buf[i], &origPose[mappedID], sizeof(Transform) );
		}
	}

	postProcessPose( buf, origPose );

	ERCharacter* originalCharacter = anim->m_characterResource;
	anim->m_characterResource = character;
	EAnimController_ComputeModelPose( anim, root );
	anim->m_characterResource = originalCharacter;

	anim->m_pose[71] = origModelPose[71];

	free( origPose );
	free( origModelPose );
}
