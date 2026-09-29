class AnimNotify_Script extends AnimNotify
	native;

var() name NotifyName;
var() bool PlayOnController;

cpptext
{
	// AnimNotify interface.
	virtual void Notify( UMeshInstance *Instance, AActor *Owner );
	virtual void SetValuesFrom(UAnimNotify_Script *in)
	{
		Super::SetValuesFrom(in);
		NotifyName = in->NotifyName;
		PlayOnController = in->PlayOnController;
	}
	virtual void SetValuesTo(UAnimNotify_Script *out)
	{
		Super::SetValuesTo(out);
		out->NotifyName = NotifyName;
		out->PlayOnController = PlayOnController;
	}
}

defaultproperties
{
    NotifyName="NotifyAction"
    PlayOnController=true
}