class ESoundTrigger extends Actor
	placeable SoundActor;

#exec Texture Import File=..\Engine\Textures\ic_speaker.pcx Name=ic_speaker Mips=Off MASKED=1 NOCONSOLE

struct EDynamicVolumetricUpdate
{
	var() Actor SoundVolume;
	var() int	RandFXPolyphony;
	var() float RandFXLaunchFrequency;
	var() float FollowerSpeed;
};

var		bool				bAlreadyVisited;
var()   bool				bTriggerOnlyOnce;
var()	bool						bQuietWhenCrouched;
var()	bool						NPCTrigger;
var()	bool						bMakeAINoise;

var		Pawn						PawnInstigator;
var()	Sound						SoundEvent;
var()	float						Radius;
var()   float						NoiseDelay;
var()	ESoundSlot					SoundType;

var()	Array<Actor>	LinkedActors;
var()   Array<Sound>	LinkedSoundEvents;
var()   Array<EDynamicVolumetricUpdate> VolumetricSoundEvents;
var()	float			VolumetricDelay;
var()   bool			SwitchAmbientOnLinkedActors;
var()   Sound			SwitchAmbientPlay;
var()   Sound			SwitchAmbientStop;

var(Sound)(Masking) Sound	MaskingLoopSound;
var(Sound)(Masking) Sound	MaskingStopLoopSound;
var(Sound)(Masking) SoundData float	NonMaskingIntervalHigh;
var(Sound)(Masking) SoundData float	NonMaskingIntervalLow;
var(Sound)(Masking) SoundData float	MaskingIntervalHigh;
var(Sound)(Masking) SoundData float	MaskingIntervalLow;
var float	CycleCounter;
var bool	bStopped;
var bool	bUpdateV;
var float	vTime;

function PostBeginPlay()
{
	if ( MaskingLoopSound != None )
		CycleCounter = NonMaskingIntervalHigh;
}

/*-----------------------------------------------------------*\
|															 |
| Touch                                                      |
|                                                            |
\*-----------------------------------------------------------*/
function Touch(actor Other)
{
	local Pawn P;
	local vector HitLocation, HitNormal;
	local float SoundDuration;
	local Actor TraceResult;
	local INT iSoundNb, iActorNb;

	//cast the actor in Pawn
	P = Pawn(Other);
	PawnInstigator = P;

	if(P != None)
	{
		if( (P.controller.bIsPlayer && !( bQuietWhenCrouched && P.bIsCrouched )) || ( NPCTrigger && P.controller.IsA('EAIController') ) )
		{
			TraceResult = Trace( HitLocation, HitNormal, Other.Location, Location, , , ETT_AsProj, true);
			// make sure not touching through wall
			if ( TraceResult == Other || TraceResult == None )
			{
				if(!(bAlreadyVisited && bTriggerOnlyOnce))
				{
					if (!IsPlayingAnyActor(SoundEvent))
					{
						bAlreadyVisited=true;

						//send AI sound
						if(bMakeAINoise && P.controller.bIsPlayer)
						{
							PlaySound(SoundEvent, SoundType, 0.0f, FADE_LINEAR, 50.0f, false);
							if ( NoiseDelay == 0.0f )
							{
								if ( P.SoundWalkingRatio <= 0.65f )
									P.MakeNoise(Radius, AI_HEAR_QUIET_FOOTSTEP,P.Location, P);
								else
									P.MakeNoise(Radius, AI_HEAR_HEAVY_FOOTSTEP,P.Location, P);
							}
							else
								SetTimer( NoiseDelay, false );

						}
						else
							PlaySound(SoundEvent, SoundType);
					}

					for ( iActorNb = 0; iActorNb < LinkedActors.Length; iActorNb++ )
					{
						if ( LinkedActors[iActorNb] != None && !LinkedActors[iActorNb].IsInState('s_Malfunctioning') )
						{
							if ( LinkedSoundEvents.Length != 0 )
							{
								for(iSoundNb = 0; iSoundNb < LinkedSoundEvents.Length; iSoundNb++)
								{
									LinkedActors[iActorNb].PlaySound(LinkedSoundEvents[iSoundNb], SLOT_SFX);
								}
							}
						}
					}

					//Check Volumetric
					if ( VolumetricSoundEvents.Length != 0 )
					{
						if ( VolumetricDelay == 0.0 )
							UpdateVolumetric();
						else
						{
							bUpdateV = true;
							SetTimer( VolumetricDelay, false );
						}
					}

					if ( SwitchAmbientOnLinkedActors )
					{
						for ( iActorNb = 0; iActorNb < LinkedActors.Length; iActorNb++ )
						{
							if ( LinkedActors[iActorNb] != None && !LinkedActors[iActorNb].IsInState('s_Malfunctioning') )
							{
								LinkedActors[iActorNb].PlaySound( LinkedActors[iActorNb].AmbientStopSound, SLOT_SFX );
								LinkedActors[iActorNb].bInAmbientRange = false;
								LinkedActors[iActorNb].AmbientPlaySound = SwitchAmbientPlay;
								LinkedActors[iActorNb].AmbientStopSound = SwitchAmbientStop;
							}
						}
					}
				}
			}
		}
	}
}

function Timer()
{
	if ( bUpdateV )
	{
		UpdateVolumetric();
		bUpdateV = false;
	}
	else
	{
		if ( PawnInstigator.SoundWalkingRatio <= 0.65f )
			PawnInstigator.MakeNoise(Radius, AI_HEAR_QUIET_FOOTSTEP,PawnInstigator.Location, PawnInstigator);
		else
			PawnInstigator.MakeNoise(Radius, AI_HEAR_HEAVY_FOOTSTEP,PawnInstigator.Location, PawnInstigator);
	}
}

function Trigger(Actor other, Pawn EventInstigator, optional Name EventID)
{
	PlaySound(SoundEvent, SoundType);
}

function Tick(float Delta)
{
	if ( NonMaskingIntervalHigh != 0.0 && MaskingIntervalHigh != 0.0 )
	{
		CycleCounter -= Delta;

		if ( CycleCounter <= 0.0f )
		{
			if ( IsMasking )
			{
				IsMasking = false;
				if ( NonMaskingIntervalLow != 0.0f )
					CycleCounter = RandRange( NonMaskingIntervalLow, NonMaskingIntervalHigh );
				else
					CycleCounter = NonMaskingIntervalHigh;
			}
			else
			{
				IsMasking = true;
				if ( MaskingIntervalLow != 0.0f )
					CycleCounter = RandRange( MaskingIntervalLow, MaskingIntervalHigh );
				else
					CycleCounter = MaskingIntervalHigh;
			}
		}

		if ( PlayMasking )
		{
			if ( IsMasking && bStopped == true )
			{
				bStopped = false;
				PlaySound( MaskingLoopSound, SLOT_SFX, 0.0f, FADE_LINEAR, GetdBValueFromIntensity(MaskingIntensity), true );
			}
			else if ( !IsMasking && bStopped == false )
			{
				bStopped = true;
				PlaySound( MaskingStopLoopSound, SLOT_SFX );
			}
		}
		else if ( bStopped == false )
		{	
			bStopped = true;
			PlaySound( MaskingStopLoopSound, SLOT_SFX );
		}
	}
}

function UpdateVolumetric()
{
	local int i;

	for ( i = 0; i < VolumetricSoundEvents.Length; i++ )
	{
		ESoundVolume(VolumetricSoundEvents[i].SoundVolume).SetDynamicParams( 
			VolumetricSoundEvents[i].RandFXPolyphony,
			VolumetricSoundEvents[i].RandFXLaunchFrequency,
			VolumetricSoundEvents[i].FollowerSpeed );
	}
}

defaultproperties
{
    NPCTrigger=True
    bHidden=True
    bUseCollision=True
    Texture=Texture'Echelon.ic_speaker'
    CollisionRadius=40.000000
    CollisionHeight=40.000000
    ColFlagPlayer=ECF_Detect
    ColFlagNPC=ECF_Detect
}
