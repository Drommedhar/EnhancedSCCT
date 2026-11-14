class EVariable extends actor
	native;

event String GetLevelVariableValueStrings()
{
	return "<No information for level variables; Recompile patterns in the  Pattern Editor.>";
}
event String GetGameVariableValueStrings()
{
	return "<No information for game variables; Recompile patterns in the Pattern Editor..>";
}

defaultproperties
{
    bHidden=True
}