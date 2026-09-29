class AnimNotify extends Object
	native
	abstract
	NoUniqueName
	editinlinenew
	hidecategories(Object)
	collapsecategories;

var transient int Revision;
var() bool	PlayOnlyFoward;
var() bool	PlayOnlyReverse;

cpptext
{
	// AnimNotify interface.
	virtual void Notify( UMeshInstance *Instance, AActor *Owner ) {};
	virtual void SetValuesFrom(UAnimNotify *in)
	{
		Revision = in->Revision;
		PlayOnlyFoward = in->PlayOnlyFoward;
		PlayOnlyReverse = in->PlayOnlyReverse;
	}
	virtual void SetValuesTo(UAnimNotify *out)
	{
		out->Revision = Revision;
		out->PlayOnlyFoward = PlayOnlyFoward;
		out->PlayOnlyReverse = PlayOnlyReverse;
	}
}
