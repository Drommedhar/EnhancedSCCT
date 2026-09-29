//=============================================================================
//  ESoundVolume.uc : This class allow to have sound when the player enter 
//					   and leave a Volume.  All other volume should derive this
//                     class in order to allow sound designer to reuse other 
//                     volume already placed by a level designer
//
//  Copyright 2001 Ubi Soft, Inc. All Rights Reserved.
//
//  Revision history:
//    2001/01/13 * Created by Eric Begin
//============================================================================//
class ESoundVolume extends PhysicsVolume
	native;

enum EShapeType
{
	SHAPE_SQUARE,
	SHAPE_SPHERE
};

var (Sound) SoundData array<Sound> m_EntrySound;
var (Sound) SoundData array<Sound> m_ExitSound;
var (Sound) SoundData ESoundSlot   m_eSoundSlot;
var (Sound) SoundData bool		 NPCTrigger;

var (VolumetricSound) SoundData bool		 VolumetricObject;
var	(VolumetricSound) SoundData EShapeType VolumeShape;
var	(VolumetricSound) SoundData EShapeType ActivationShape;

var (VolumetricSound) SoundData float VolumeRadius;
var (VolumetricSound) SoundData float VolumeSphereNbSides;

var (VolumetricSound) SoundData float FollowerActivationSphereRadius;
var (VolumetricSound) SoundData float FollowerActivationBoxHeight;
var (VolumetricSound) SoundData float FollowerActivationBoxWidth;
var (VolumetricSound) SoundData float FollowerActivationBoxDepth;
var (VolumetricSound) SoundData float FollowerDeActivationSphereRadius;
var (VolumetricSound) SoundData float FollowerDeActivationBoxHeight;
var (VolumetricSound) SoundData float FollowerDeActivationBoxWidth;
var (VolumetricSound) SoundData float FollowerDeActivationBoxDepth;
var (VolumetricSound) SoundData float RandomFXActivationSphereRadius;
var (VolumetricSound) SoundData float RandomFXActivationBoxHeight;
var (VolumetricSound) SoundData float RandomFXActivationBoxWidth;
var (VolumetricSound) SoundData float RandomFXActivationBoxDepth;
var (VolumetricSound) SoundData float RandomFXDeActivationSphereRadius;
var (VolumetricSound) SoundData float RandomFXDeActivationBoxHeight;
var (VolumetricSound) SoundData float RandomFXDeActivationBoxWidth;
var (VolumetricSound) SoundData float RandomFXDeActivationBoxDepth;

var (VolumetricSound) SoundData float ListenerMinRay;
var (VolumetricSound) SoundData float ThetaAngle;
var (VolumetricSound) SoundData int   NbFollowers;
var (VolumetricSound) SoundData array<Sound> FollowersSoundEvents;

var (VolumetricSound) SoundData float RandomFXMinRay;
var (VolumetricSound) SoundData float RandomFXMaxRay;
var (VolumetricSound) SoundData Sound RandomFXEvent;

var (VolumetricSound) SoundData int   RandomFXNbPolyphony;
var (VolumetricSound) SoundData float RandomFXLaunchFreq;
var (VolumetricSound) SoundData float FollowerSpeed;

var (VolumetricSound) SoundData float FadeIn;
var (VolumetricSound) SoundData ESoundFadeType FadeINCurve;
var (VolumetricSound) SoundData float FadeOut;
var (VolumetricSound) SoundData ESoundFadeType FadeOUTCurve;

var transient int VSHandle;
var transient int StructPtr;
var vector CenterPos;
var float Height;
var float OffsetAngle;
var int  PolyBackup;
var bool NeedUpdate;

function PostBeginPlay()
{
	Super.PostBeginPlay();

	if ( VolumetricObject )
	{
		SetCollision(false);
		Priority = -1000000;

		if ( RandomFXEvent == None )
		{
			NeedUpdate = true;
			RandomFXNbPolyphony = 0;
		}
	}
}

event PawnEnteredVolume(Pawn Other)
{
    local INT iSoundIndex;
	Super.PawnEnteredVolume(Other);

    if( !VolumetricObject && (Other.IsHumanControlled() || NPCTrigger) )
	{        
        for (iSoundIndex = 0; iSoundIndex < m_EntrySound.Length; iSoundIndex++)
        {
            PlaySound(m_EntrySound[iSoundIndex], m_eSoundSlot);
        }
	}
}

event PawnLeavingVolume(Pawn Other)
{
    local INT iSoundIndex;
	Super.PawnLeavingVolume(Other);
    
    if( !VolumetricObject && (Other.IsHumanControlled() || NPCTrigger) )
	{
		for (iSoundIndex = 0; iSoundIndex < m_ExitSound.Length; iSoundIndex++)
        {
            PlaySound(m_ExitSound[iSoundIndex], m_eSoundSlot);
        }
	}
}

function SetDynamicParams(int Poly, float Launch, float FSpeed )
{
	RandomFXNbPolyphony = Poly;
	RandomFXLaunchFreq = Launch;
	FollowerSpeed = FSpeed;
	NeedUpdate = true;
}
cpptext
{
#ifndef RETAIL
	virtual void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif
	FVector GetCenterPos();
	float GetHeight();
}

defaultproperties
{
    m_eSoundSlot=SLOT_Ambient
    ListenerMinRay=250.000000
    ThetaAngle=65.000000
    FollowerSpeed=0.620000
    FadeIn=1.500000
    FadeOut=6.000000
    FadeOUTCurve=FADE_LOG
    bUseCollision=False
    ColFlagPlayer=ECF_Detect
}
