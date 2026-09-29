class RotationComponent extends Object
	hideCategories(Object)
	editInLineNew
	native;

var(Movement) rotator	RotationRate;		// Change in rotation per second.
var(Movement) rotator	DesiredRotation;	// Physics will smoothly rotate actor to this rotation if bRotateToDesired.
var(Movement) bool		bFixedRotationDir;	// Fixed direction of rotation.
var(Movement) bool		bRotateToDesired;	// Rotate to DesiredRotation.
