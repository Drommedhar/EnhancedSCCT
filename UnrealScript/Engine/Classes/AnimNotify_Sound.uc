class AnimNotify_Sound extends AnimNotify
	native;

var() sound Sound;
var() AIEventType NoiseType;
var() float Noise_dB_Level;
var() Actor.ESoundSlot SoundSlot;
var() bool LoopingSound;

cpptext
{
	// AnimNotify interface.
	virtual void Notify( UMeshInstance *Instance, AActor *Owner );
	virtual void SetValuesFrom(UAnimNotify_Sound *in)
	{
		Super::SetValuesFrom(in);
		Sound = in->Sound;
		NoiseType = in->NoiseType;
		Noise_dB_Level = in->Noise_dB_Level;
		SoundSlot = in->SoundSlot;
		LoopingSound = in->LoopingSound;
	}
	virtual void SetValuesTo(UAnimNotify_Sound *out)
	{
		Super::SetValuesTo(out);
		out->Sound = Sound;
		out->NoiseType = NoiseType;
		out->Noise_dB_Level = Noise_dB_Level;
		out->SoundSlot = SoundSlot;
		out->LoopingSound = LoopingSound;
	}
}

