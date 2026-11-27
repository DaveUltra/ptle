#include "CharacterInfo.h"

#include "MoreMath.h"

#include "ptle/EAnimController.h"
#include "ptle/ERCharacter.h"

#include "utils/func.h"

#include <stdlib.h>
#include <string.h>


GET_METHOD( 0x621120, EResource*, LoadAsset, void*, uint32_t, void*, void* );
GET_METHOD( 0x61B860, void, EAnimController_ComputeModelPose, EAnimController*, Matrix4f* );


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
