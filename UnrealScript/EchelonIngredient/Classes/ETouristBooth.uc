class ETouristBooth extends EGameplayObjectDisplay;

var() Sound AnnouncementSound;
var() float NoiseRadius;
var float SoundLength;
var float StartTime;

auto state s_DisplayOff
{
	function BeginState()
	{
		Super.BeginState();
		Interaction.SetCollision(true);
	}

	function Trigger( Actor Other, Pawn EventInstigator, optional Name EventID )
	{
		SoundLength = GetSoundDuration( AnnouncementSound );
		Super.Trigger(Other, EventInstigator, EventID);
	}
}

state s_DisplayOn
{
	function BeginState()
	{
		Super.BeginState();
		PlaySound( AnnouncementSound, SLOT_SFX );
		SetTimer( SoundLength, false );
		StartTime = Level.TimeSeconds;
		Interaction.SetCollision(false);
	}

	function Tick( float Delta )
	{
		if ( Level.TimeSeconds - StartTime > 1.0f )
		{
			MakeNoise( NoiseRadius, AI_HEAR_OBJECT, Location, self );
			StartTime = Level.TimeSeconds;
		}
	}

	function Timer()
	{
		GotoState('s_DisplayOff');
	}
}

state s_Malfunctioning
{
	function BeginState()
	{
		Super.BeginState();
		StopSound( AnnouncementSound );
	}
}

defaultproperties
{
    bDamageable=false
}