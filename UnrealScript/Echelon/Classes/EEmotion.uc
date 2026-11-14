class EEmotion extends Object
	config(SplinterCell3Settings)
	native;

//if this change, also change MeshEditProps.uc to reflect stuff up as well as SequEditProps
const	EMT_Neutral =	   	0;
const	EMT_Stress =		   	1;
const	EMT_Hurt =		   	2;
const	EMT_OutofBreath =   	3;
const	EMT_Surprise =	   	4;
const	EMT_Pain =		   	5;
const	EMT_Relief =		   	6;
const	EMT_Curious =	   	7;
const	EMT_Satisfaction =  	8;
const	EMT_Deception =	   	9;
const	EMT_Precision =	  	10;
const	EMT_AtWork =		  	11;
const	EMT_Dead =		  	12;
const	EMT_Unconscious =  	13;
const	EMT_Waiting =	  	14;
const	EMT_Falls =		  	15;
const	EMT_Grab =		  	16;
const	EMT_Electrocution =	17;
const	EMT_Fire =			18;
const	EMT_Pickup =			19;
const	EMT_Drop =			20;
const	EMT_Rappeling =		21;
const	EMT_Trade =			22;
const	EMT_Balance =		23;
const	EMT_PartnerDied =	24;
const	EMT_Grabbed =		25;
const	EMT_GrabMove =		26;
const	EMT_Whistle =		27;
const	EMT_MAX =		  	28;

//emotions that has to play one after each other
struct native EmotionQueue
{
	var BYTE 		m_Emotion;
	var FLOAT 		m_EmotionDuration;
	var FLOAT 		m_EmotionRemainingTime;			//when at zero, quits the queue
};

var array<BYTE>		m_EmotionsStrength;				//strength of each emotions, set to 0 in Init()
var array<FLOAT>	m_EmotionTimeToReachStrength;	//how many seconds will it take to reach the strength specified
var array<FLOAT>	m_EmotionDuration;				//current duration of the facial
var array<FLOAT>	m_EmotionFadeInTime;			//fadeintime, this time is not included in m_EmotionDuration

var array<BYTE>		m_EmotionsStack;				//accumulates call of momentaneous facials
var array<BYTE>		m_EmotionsStackRnd;				//what is the random facial number currently playing
var array<FLOAT>	m_EmotionsStackTimeStamp;		//and their time of call...will fade away
var array<BYTE>		m_EmotionsStackPrio;			//cache priority of this emotion
var array<Name>		m_EmotionsStackNotifyName;		//anim nam caller if coming from notify

var array<EmotionQueue> m_EmotionsStackSequenceQueue;	//when more than one facial are chained to play one after another and not at the same time

//working vars
var EPawn		ECharacter;			//who's emotion is it

native(1197) final function SetMood(BYTE inEmotionIndex, BYTE inEmotionStrength, FLOAT in_InFadeTime, FLOAT in_InTime, FLOAT in_InDuration, bool RandomizeIfAlreadythere);
native(1230) final function UnSetMood(BYTE inEmotionIndex);
native(1198) final function Init();
native(1235) final function bool IsFacialPlaying(BYTE inEmotionIndex);
native(1237) final function float GetRemainingTime(BYTE inEmotionIndex); //returns remaining time of facial to be played (negative number means that facial is not played)
native(1238) final function RandomizeSameMood(BYTE inEmotionIndex);
native(1239) final function ClearAllEmotions();  //clears everything, emotion stack, emotion queue and facial channel

cpptext
{
	void Init();
	void Tick(FLOAT DeltaSeconds);
	void SetMoodIn(BYTE inEmotionIndex, BYTE inEmotionStrength, FLOAT in_InFadeTime, FLOAT in_InTime, FLOAT in_InDuration, UBOOL inReRandomized, FName in_notifyanimname=NAME_None);
	UBOOL RetrieveFacialInfo(INT in_index, INT in_numrnd, UBOOL &out_ispermanent, FName &out_animname);
	void AddOnStack(BYTE inEmotionIndex, BYTE inEmotionStrength, FLOAT in_InFadeTime, FLOAT in_InTime, FLOAT in_InDuration, FLOAT in_rndmood, FName in_notifyanimname=NAME_None );
	void AssignStackVal(INT in_stackind, BYTE inEmotionIndex, BYTE inEmotionStrength, FLOAT in_InFadeTime, FLOAT in_InTime, FLOAT in_InDuration, FLOAT in_rndmood, BYTE in_prio, FName in_notifyanimname=NAME_None );
	void RemoveFromStack(INT inStackIndex, UBOOL reinitmood );
	INT GetMoodIndexOnStack(INT in_Emotionindex);
	INT GetMoodIndexOnStackFromAnimNotify(FName in_notifyName);
	INT GetRandomFacialVal(INT in_index);
	INT CalculateRandFacialForMood(INT in_index);
	INT IsMomentaneousFacialPlaying(INT inEmotionIndex);
	void CheckForMomentaneousFacial();
	INT GetPriority(BYTE inEmotionIndex);
	void QueueEmotion(BYTE inEmotionIndex, FLOAT in_duration);
	void ClearAllEmotions();
	void ClearEmotionStack();
	void ClearEmotionQueue();
}

