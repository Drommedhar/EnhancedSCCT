class EWaveBlast extends Actor;

var Sound BlastSound;
var Sound ImpactSound;
var float MaxDistance, CurrentDistance;
var float Speed, Delay;
var vector Direction, InitialPos, InitialDir;
var bool PlayImpact, Launched, UseSounds;
var Actor Owner;

function Init()
{
	local Actor Hit;
	local vector HitLocation, HitNormal;
	local material HitMaterial;

	InitialPos = Location;
	Launched = false;

	InitialDir = Owner.Location - Location;
	InitialDir = Normal(InitialDir);

	//Check if we're gonna reach the Max Distance
	Hit = Trace( HitLocation, HitNormal, Location + ( MaxDistance * Direction ), Location, , HitMaterial );

	if ( Hit != None )
	{
		MaxDistance = VSize(HitLocation - Location);
		PlayImpact = true;
		SurfaceType = HitMaterial.SurfaceType;
	}
	else
		PlayImpact = false;

	if ( Delay > 0.0f )
	{
		SetTimer( Delay, false );
	}
	else
	{
		if ( UseSounds )
			PlaySound( BlastSound, SLOT_SFXNoOcc );
		Launched = true;
	}
}

function Timer()
{
	if ( UseSounds )
		PlaySound( BlastSound, SLOT_SFXNoOcc );
	Launched = true;
}

function Tick(float Delta)
{
	local vector CurrentDir;
	local rotator Adj;

	if ( Launched )
	{
		CurrentDir = Owner.Location - InitialPos;
		CurrentDir = Normal(CurrentDir);

		//update direction if Sam's moving
		if ( CurrentDir != InitialDir )
		{
			Adj = Rotator(CurrentDir)-Rotator(InitialDir);
			Direction = Direction >> Adj;
			InitialDir = CurrentDir;
		}

		//Update Pos
		CurrentDistance += (Speed * Delta);

		if ( CurrentDistance > MaxDistance )
		{
			if ( UseSounds )
				StopSound( BlastSound );

			if ( PlayImpact && UseSounds )
				PlaySound( ImpactSound, SLOT_SFXNoOcc );

			Destroy();
		}
		else
			SetLocation( InitialPos + (CurrentDistance * Direction) );
	}
}

defaultproperties
{
    bHidden=true
}