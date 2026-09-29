class TexTransformBasic extends TexTransform
	editinlinenew
	native;

var(InitialState) float ScalingU, ScalingV;
var(InitialState) float PanU, PanV;
var(InitialState) float Roll;
var(Animation) float PanSpeedU, PanSpeedV;
var(Animation) float RollSpeed;
var(Animation) float FramesU, FramesV;

defaultproperties
{
    ScalingU=1.0000000
    ScalingV=1.0000000
}