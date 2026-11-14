//------------------------------------------------------------------------------------
//-
//- This class is used to dispatch Speech (Conversation or Interrogation on 1 or n Npc)
//- o Will assign the conversation to anyone's zone interaction but only 1 can use it.
//- o The pattern will flag its state to manage multiple conversation.
//-
//------------------------------------------------------------------------------------
class ESpeechDispatcher extends Actor
	hideCategories(Advanced, AI, CollFlag, Collision, Display, DL, EchelonHeat, EchelonModifier, Havok, Interaction, LightList, Movement, Sound, Surface, Wind, Object)
	placeable
	native;

#exec Texture Import File=..\Echelon\Textures\ic_speech.pcx Name=S_Speech Mips=Off MASKED=0 NOCONSOLE

enum eSpeechType
{
	eSPEECH_Interrogation,
	eSPEECH_Conversation,
	eSPEECH_Both,
};

struct native stSpeechInfo
{
	var() class<EPattern>	SpeechClass;
	var() eSpeechType		SpeechType;
	var() editconst	bool	bDispatched;
	var   EPattern			SpeechObj;
};

var() array<stSpeechInfo>		SpeechInfos;	// LD specified pattern class for this speech (Conversation or Interrogation)
var() array<EPawn>				Speechers;		// Npc's having the speech
var() bool						bActive;

function Trigger(Actor Other, Pawn EventInstigator, optional name EventID)
{
	Super.Trigger(Other, EventInstigator, EventID);
	switch (EventID)
	{
		case 'Toggle':
			bActive = !bActive;
			break;
		case 'Activate':
			bActive = true;
			break;
		case 'Deactivate':
			bActive = false;
			break;
	}
}

cpptext
{
	virtual void PreBeginPlay();
#ifndef RETAIL
	virtual void CheckForErrors();
	virtual void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif
	void	InitDispatcher();

	UBOOL	SpeechAvailable( const eSpeechType &type );
	void	GetSpeech( AEPawn *npc, const eSpeechType &type, AEPattern **speech );
	void	ReplaceActorWithNewActor(AActor* Actor, AActor* NewActor);
}

defaultproperties
{
    bActive=True
    bHidden=True
    Texture=Texture'Echelon.S_Speech'
}