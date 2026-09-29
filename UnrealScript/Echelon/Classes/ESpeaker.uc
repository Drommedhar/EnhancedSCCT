class ESpeaker extends Actor
	native;

// 4.0 Ambiance system
//		
//	X	 X        X = ESpeaker
//	 \	/
//	  \/		
//   Sam		
//    /\		
//   /  \		
//  X    X		

var ESurroundAmbience Owner;
var transient Sound CurrentSound;
var float CurrVolume;
var float CurrDist;
var bool IsPlaying;
var bool IsClosest;
var bool UseOcclusion;
var float OcclusionRatio;
var int Id;
var float SplitPad;

cpptext
{
	void Init(USound* snd, int _Id);
	void Stop();
	void PlayAndSetVolume( USound* snd, float NewVol, UBOOL SlowTrans );
	void SetOcclusionValue(float Value);
	void SetOcclusion(bool bOn, bool bForce);
}

defaultproperties
{
    bHidden=true
}