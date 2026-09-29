class TexTransformOscillator extends TexTransform
	editinlinenew
	native;

var(InitialState) float ScalingU, ScalingV;
var(InitialState) float PanU, PanV;
var(Animation) float ScalingAmplU, ScalingAmplV;
var(Animation) float ScalingFreqU, ScalingFreqV;
var(Animation) float PanAmplU, PanAmplV;
var(Animation) float PanFreqU, PanFreqV;
var(Animation) float PanPhaseShift;

defaultproperties
{
    ScalingU=1.0000000
    ScalingV=1.0000000
}