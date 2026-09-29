class WindMaker extends Object
	editinlinenew
	hidecategories(Object)
	native;

var() vector windMin;
var() vector windMax;
var() vector windScale;
var() vector windPan;
var   vector windBlow;

// sensitivity vectors
// >1.0 to amplify, 0.0 to nullify

// wind sensitivity
var() vector windSensitivity; 

// noise (turbulence) sensitivity
var() vector windTurbulenceSensitivity; 

// scale of windMin and windMax member by current noisedWindBlow vector
// this vector must be != 0 and noisedWindBlow != 0, else windMin and windMax keep their original values
var() vector windMinMaxSensitivity; 

// true will ignore any turbulence and will use the main wind velocity
var() bool   dontUseNoise;   

// result of noise
var   vector noisedWindBlow;

// actor's seed to compute noise factor
var   float  noiseSeed;

defaultproperties
{
    windMin=(X=-100.0000000,Y=-100.0000000,Z=0.0000000)
    windMax=(X=100.0000000,Y=100.0000000,Z=0.0000000)
    windScale=(X=1.0000000,Y=1.0000000,Z=1.0000000)
    windPan=(X=1.0000000,Y=1.0000000,Z=1.0000000)
    windSensitivity=(X=1.0000000,Y=1.0000000,Z=1.0000000)
    windTurbulenceSensitivity=(X=1.0000000,Y=1.0000000,Z=1.0000000)
    noiseSeed=-1.0000000
}