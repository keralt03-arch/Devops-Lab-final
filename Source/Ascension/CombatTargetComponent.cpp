// Copyright Epic Games, Inc. All Rights Reserved.

#include "CombatTargetComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "GameFramework/Actor.h"

UCombatTargetComponent::UCombatTargetComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

FVector UCombatTargetComponent::GetGrappleAttachWorldLocation(const FVector& FallbackWorldPoint) const
{
	if (GrappleAttachComponent != nullptr)
	{
		const FTransform CompTransform = GrappleAttachComponent->GetComponentTransform();
		if (GrappleSocketName != NAME_None && GrappleAttachComponent->DoesSocketExist(GrappleSocketName))
		{
			return GrappleAttachComponent->GetSocketLocation(GrappleSocketName)
				+ CompTransform.TransformVectorNoScale(GrappleLocalOffset);
		}
		return CompTransform.TransformPosition(GrappleLocalOffset);
	}

	if (GrappleSocketName != NAME_None)
	{
		if (const AActor* Owner = GetOwner())
		{
			TArray<UMeshComponent*> MeshComponents;
			Owner->GetComponents<UMeshComponent>(MeshComponents);
			for (const UMeshComponent* MeshComp : MeshComponents)
			{
				if (MeshComp != nullptr && MeshComp->DoesSocketExist(GrappleSocketName))
				{
					return MeshComp->GetSocketLocation(GrappleSocketName);
				}
			}
		}
	}

	return FallbackWorldPoint;
}

ECombatHitResult UCombatTargetComponent::EvaluateHitComponent(const UPrimitiveComponent* HitComp, float& OutDamageMultiplier) const
{
	OutDamageMultiplier = 1.0f;
	if (HitComp == nullptr)
	{
		return ECombatHitResult::Normal;
	}

	if (WeakPointTag != NAME_None && HitComp->ComponentHasTag(WeakPointTag))
	{
		OutDamageMultiplier = (HighValueWeakPointTag != NAME_None && HitComp->ComponentHasTag(HighValueWeakPointTag))
			? HighValueWeakPointDamageMultiplier
			: WeakPointDamageMultiplier;
		return ECombatHitResult::WeakPointCrit;
	}

	if (ArmorPlateTag != NAME_None && HitComp->ComponentHasTag(ArmorPlateTag))
	{
		OutDamageMultiplier = ArmorDamageMultiplier;
		return ECombatHitResult::ArmorDeflected;
	}

	return ECombatHitResult::Normal;
}

ECombatHitResult UCombatTargetComponent::EvaluateHit(const FHitResult& Hit, float& OutDamageMultiplier) const
{
	const ECombatHitResult CompResult = EvaluateHitComponent(Hit.GetComponent(), OutDamageMultiplier);
	if (CompResult != ECombatHitResult::Normal || WeakPointCoreComponent == nullptr)
	{
		return CompResult;
	}

	const FVector RayStart = Hit.TraceStart;
	FVector RayEnd = Hit.TraceEnd;
	if ((RayEnd - RayStart).IsNearlyZero())
	{
		return CompResult;
	}

	// Extend slightly past the outer intercept point so inner weak-point core geometry is reached.
	const FVector RayDir = (RayEnd - RayStart).GetSafeNormal();
	const FVector ExtendedEnd = Hit.ImpactPoint + RayDir * 240.0f;

	if (WeakPointCoreComponent->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
	{
		FHitResult CoreHit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(CombatTargetCoreTrace), false, GetOwner());
		if (WeakPointCoreComponent->LineTraceComponent(CoreHit, RayStart, ExtendedEnd, Params))
		{
			OutDamageMultiplier = WeakPointDamageMultiplier;
			return ECombatHitResult::WeakPointCrit;
		}
	}
	else if (WeakPointCoreFallbackRadius > KINDA_SMALL_NUMBER)
	{
		const FVector CoreCenter = WeakPointCoreComponent->GetComponentLocation();
		const float DistSq = FMath::PointDistToSegmentSquared(CoreCenter, RayStart, ExtendedEnd);
		if (DistSq <= FMath::Square(WeakPointCoreFallbackRadius))
		{
			OutDamageMultiplier = WeakPointDamageMultiplier;
			return ECombatHitResult::WeakPointCrit;
		}
	}

	return CompResult;
}

bool UCombatTargetComponent::IsTargetDead() const
{
	if (bIsDead)
	{
		return true;
	}

	if (const AActor* Owner = GetOwner())
	{
		return !IsValid(Owner) || Owner->IsActorBeingDestroyed() || Owner->ActorHasTag(FName(TEXT("Dead")));
	}

	return true;
}
