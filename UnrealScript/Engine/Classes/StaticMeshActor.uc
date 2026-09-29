//=============================================================================
// StaticMeshActor.
// An actor that is drawn using a static mesh(a mesh that never changes, and
// can be cached in video memory, resulting in a speed boost).
//=============================================================================

class StaticMeshActor extends Actor
	native
	placeable;

var Matrix globalMatrix;
var byte globalValid; // cant be bool because of deconstage...

var(Gameplay) bool		bElectric;
var(Gameplay) byte		StaticInvIntensity;

//Sound trigger features added to static mesh
var	   bool				 bAlreadyVisited;

var(Sound)(Trigger)  SoundData bool		bTriggerOnlyOnce;
var(Sound)(Trigger)  SoundData bool		bQuietWhenCrouched;
var(Sound)(Trigger)  SoundData bool		bMakeAINoise;
var(Sound)(Trigger)  SoundData bool		NPCTrigger;
var(Sound)(Trigger)  SoundData ESoundSlot SoundType;
var(Sound)(Trigger)  SoundData Sound		SoundEvent;
var(Sound)(Trigger)  SoundData float		Radius;

var(Sound)(Occlusion) SoundData bool    SoundOccluder;

var Sound	BulletHitMetal;

var float	OpeningFactor;

// display extensions
var(Display) editinlineuse Texture Environment;
var(Display) byte EnvironmentBrightness;
var(Display) byte HDRBrightness;
var(Display) bool	bUseNearestCubemap;

// wfq : the name list should be removed after all the maps are updated.
var(Display) Light	PerPixelLightsList[4];
var(Display) bool	bDisablePerPixelLights;

// Please do not remove. Needed for binary compatibility with PC version - dgenest 09-11-2004
var(Display)(AdSystem) editinline EAdInfoObject AdSystemData; // AdClient info
//

function Touch(actor Other)
{
	local Pawn P;
	local vector HitLocation, HitNormal;
	local actor TracedActor;

	//cast the actor in Pawn
	P = Pawn(Other);

	if ( SoundEvent == None )
		return;

	if(P != None)
	{
		if( (P.controller.bIsPlayer && !( bQuietWhenCrouched && P.bIsCrouched )) || ( NPCTrigger && P.controller.IsA('EAIController') ) )
		{
			TracedActor = Trace( HitLocation, HitNormal, Other.Location, Location,,,ETT_AsProj);

			// make sure not touching through wall
			if ( !TracedActor.bBSPGeometry )
			{
				if(!(bAlreadyVisited && bTriggerOnlyOnce))
				{
					if (!IsPlayingAnyActor(SoundEvent))
					{
						bAlreadyVisited=true;
						PlaySound(SoundEvent, SoundType);

						//send AI sound
						if(bMakeAINoise)
						{
							Instigator = P;
							MakeNoise(Radius, AI_HEAR_OBJECT,Location, P);
						}
					}
				}
			}
		}
	}
}

event TakeDamage( int Damage, Pawn EventInstigator, vector HitLocation, vector HitNormal, vector Momentum, EDamageType DamageType, optional int PillTag)
{
	// only for bullets
	if(DamageType == DM_None)
	{
		if ( bClimbable )
		{
			PlaySound(BulletHitMetal, SLOT_SFX);
		}
	}
}

defaultproperties
{
    NPCTrigger=True
    OpeningFactor=1.000000
    EnvironmentBrightness=255
    HDRBrightness=64
    bStatic=True
    bUseVertexLighting=True
    bEdShouldSnap=True
    bUseCollision=True
    DrawType=DT_StaticMesh
    CollisionRadius=1.000000
    CollisionHeight=1.000000
    ColFlagProj=ECF_Block
    ColFlagNPCShot=ECF_Block
    ColFlagNPCVision=ECF_Block
    ColFlagEEV=ECF_Block
}
