// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeaponConfigDataAsset.h"

float UWeaponConfigDataAsset::GetSecondsBetweenShots() const
{
	return 60.0f / FMath::Max(1.0f, FireRateRPM);
}
