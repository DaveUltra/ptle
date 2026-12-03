#pragma once

#include <stdint.h>

struct Transform;
class Matrix4f;
class EAnimController;
class EICharacter;
class ERCharacter;


class CharacterInfo
{
public:

	CharacterInfo( uint32_t modelCRC, uint32_t characterCRC, int numBones, const int* bonesMap )
		: m_modelCRC( modelCRC ), m_characterCRC( characterCRC ), m_bonesMap( bonesMap ), m_numBones( numBones )
	{
		this->calcInversePose();
	}


	virtual void postProcessPose( Transform* destPose, const Transform* harryPose ) const { };

	int findCharBoneID(int harryBoneID) const;

	void calcInversePose();

		/// Loads the character's skeleton (ERCharacter asset).
	ERCharacter* loadCharacter() const;

		/// Replaces EAnimController::ComputeModelPose() for whoever is posed as Harry but drawn as this character.
		/// Retargets Harry's pose if the anim controller uses Harry's skeleton (see poseWithOwnSkeleton()),
		/// otherwise falls back to mapLocalPose().
	void computeHarryPose( EAnimController* anim, Matrix4f* root, ERCharacter* character ) const;

		/// Retargets Harry's final pose (skinning matrices) onto the character's skeleton, in place.
		/// Each character bone rotates as much as its Harry bone did from its rest pose. Unmapped bones follow their parent.
	void retargetPose( Matrix4f* pose, const ERCharacter* character ) const;

		/// Copies Harry's local bone rotations onto the character's skeleton, then computes the pose.
		/// Note : Bones that rest at a different angle than Harry's will bend wrong.
	void mapLocalPose( EAnimController* anim, Matrix4f* root, ERCharacter* character ) const;

		/// Computes this frame's pose with the character's current skeleton.
		/// Call this in the render, before swapping skeletons, so that all of Harry's bones get blended.
	static void poseWithOwnSkeleton( EICharacter* c );

		/// Mesh chunks that use both the head and the pelvis get bound to the head only (Bittenbinder's face).
		/// Models get reloaded with each level, so call this before rendering. Returns how many bones were changed.
	static int fixModel( void* model, const ERCharacter* character );


	uint32_t m_modelCRC;      // ERModel asset.
	uint32_t m_characterCRC;  // ERCharacter asset.
	const int* m_bonesMap;    // Map of Harry's skeleton to the target character's.
	int* m_inverseBonesMap;   // Map of the character's skeleton to Harry's.
	int m_numBones;
};
