class EFurniture extends StaticMeshActor
	native;

var(AI)(Pattern)	name			PatternID;
var(AI)(Pattern)	name			PatternLabel;

native(3463) final function TriggerPattern();

cpptext
{
	void TriggerPattern();
}

defaultproperties
{
    StaticMesh=StaticMesh'Ingredients_obj.Misc.G_O'
}