class ESniperNoise extends Object
	config(SplinterCell3Settings);

var(Noise)	config	float	pitchSize;
var(Noise)	config	float	pitchSpeed;
var(Noise)	config	float	yawSize;
var(Noise)	config	float	yawSpeed;
var(Noise)	config	float	noiseUpSpeed;
var(Noise)	config	float	noiseDownSpeed;

var(Recoil)	config	float	recoilUpSpeed;
var(Recoil)	config	float	recoilDownSpeed;
var(Recoil)	config	float	recoilFatigueUp;
var(Recoil)	config	int		recoilSize;
var(Recoil)	config	int		recoilPitchAdd;
var(Recoil)	config	int		recoilYawAdd;

var(Hold)	config	float	holdMax;
var(Hold)	config	float	tiredMax;

var					float	fatigueLevel;
var					float	noiseDamping;
var					rotator	deltaRot;
var					int		recoilAdd;
var					bool	recoilUp;
var					bool	isTired;
var					bool	bWobble;
var					bool	bRecoil;
var					LevelInfo Level;
var					float mul;

function rotator GetNoise()
{
	return deltaRot;
}

function Recoil(EPlayerController EPC, optional float extraScale)
{
	local rotator setRot;
	local float recoilScale;

	// May not have rotation recoil, just accuracy recoil
	// In this case rotation won't change, accuracy will in the weapon
	// but fatigue level will still get affected
	if (bRecoil)
	{
		// Normal scale is one for normal recoil,
		// May be beefed up depending on event calling it
		recoilScale = 1 + extraScale;

		setRot = EPC.Rotation;
		setRot.Pitch += recoilPitchAdd * recoilScale;
		if (FRand() > 0.5)
			setRot.Yaw += recoilYawAdd * recoilScale;
		else
			setRot.Yaw -= recoilYawAdd * recoilScale;

		EPC.SetRotation(setRot);
		recoilUp = true;
	}

	fatigueLevel += recoilFatigueUp;
	fatigueLevel = FClamp(fatigueLevel, 0.0, 1.0);
	if (fatigueLevel == 1.0)
		isTired = true;
}

function ResetFatigue()
{
	fatigueLevel = 0.0;
	noiseDamping = 1.0;
	deltaRot = rot(0, 0, 0);
	recoilAdd = 0;
	recoilUp = false;
	isTired = false;
}

function bool Update(float deltaTime, EPlayerController EPC, bool bCheckBreathing)
{
	local bool holding;
	local float PosVar;

	PosVar = EPC.GetSniperPosVar();

	noiseUpSpeed = DampFloat(noiseUpSpeed, default.noiseUpSpeed * PosVar, 1.0, deltaTime);
	noiseDownSpeed = DampFloat(noiseDownSpeed, default.noiseDownSpeed * PosVar, 1.0, deltaTime);
	holdMax = DampFloat(holdMax, default.holdMax * PosVar, 1.0, deltaTime);

	if (bWobble)
	{
		pitchSize = DampFloat(pitchSize, (default.pitchSize * mul) / PosVar, 100.0, deltaTime);
		yawSize = DampFloat(yawSize, (default.yawSize * mul) / PosVar, 100.0, deltaTime);
		deltaRot.yaw = Sin(Level.TimeSeconds * yawSpeed) * yawSize * noiseDamping;
		deltaRot.pitch = Sin(Level.TimeSeconds * pitchSpeed) * pitchSize * noiseDamping;
		deltaRot.pitch += recoilAdd;
	}
	else
		deltaRot.pitch = recoilAdd;

	holding = bCheckBreathing && EPC.bAltFire != 0 && !isTired;

	if (holding)
		fatigueLevel += deltaTime / holdMax;
	else
		fatigueLevel -= deltaTime / tiredMax;

	fatigueLevel = FClamp(fatigueLevel, 0.0, 1.0);

	if (fatigueLevel == 1.0)
		isTired = true;
	else if (fatigueLevel == 0.0)
		isTired = false;

	if (holding && !isTired)
	{
		if (EPC.m_holdingBreath == false)
		{
			EPC.Pawn.PlaySound(Sound'FisherEquipement.Play_FN2000Crisp', SLOT_SFX);
			EPC.Pawn.PlaySound(Sound'FisherVoice.Play_Sq_FisherHeartBeat', SLOT_SFX);

			if (!Level.bMultiplayerMap)
				EPC.Pawn.PlaySound(Sound'FisherVoice.Play_FisherBreathIn', SLOT_SFX);
			else
				EPC.Pawn.PlaySound(Sound'FisherVoice.Play_CO_Org_Brt_In', SLOT_SFX);
		}
		EPC.m_holdingBreath = true;
		noiseDamping = DampFloat(noiseDamping, 0.0, noiseDownSpeed, deltaTime);
	}
	else
	{
		if (EPC.m_holdingBreath == true)
		{
			EPC.Pawn.PlaySound(Sound'FisherVoice.Stop_Sq_FisherHeartBeat', SLOT_SFX);
			if (!Level.bMultiplayerMap)
			{
				EPC.Pawn.StopSound(Sound'FisherVoice.Play_FisherBreathOut', 0.25f);
				EPC.Pawn.AddSoundRequest(Sound'FisherVoice.Play_FisherBreathOut', SLOT_SFX, 0.25f);
			}
			else
			{
				EPC.Pawn.StopSound(Sound'FisherVoice.Play_CO_Org_Brt_Out', 0.25f);
				EPC.Pawn.AddSoundRequest(Sound'FisherVoice.Play_CO_Org_Brt_Out', SLOT_SFX, 0.25f);
			}
		}
		EPC.m_holdingBreath = false;
		noiseDamping = DampFloat(noiseDamping, 1.0, noiseUpSpeed, deltaTime);
	}

	if (recoilUp)
	{
		recoilAdd = DampInt(recoilAdd, recoilSize, recoilUpSpeed, deltaTime);
		if (recoilAdd == recoilSize)
			recoilUp = false;
	}
	else
		recoilAdd = DampInt(recoilAdd, 0, recoilDownSpeed, deltaTime);

	Level.ScreenLog("Wobble:" $ bWobble $ " Breath:" $ bCheckBreathing $ " isTired:" $ isTired $ " fatig:" $ fatigueLevel $ " noiseDamping:" $ noiseDamping $ " deltaRot:" $ deltaRot);

	return isTired;
}

defaultproperties
{
    bWobble=True
    Mul=1.0000000
}