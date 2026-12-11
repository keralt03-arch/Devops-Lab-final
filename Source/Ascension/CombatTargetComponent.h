// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatTargetComponent.generated.h"

class UPrimitiveComponent;
class USceneComponent;
struct FHitResult;

UENUM(BlueprintType)
enum class ECombatHitResult : uint8
{
	Normal UMETA(DisplayName="Normal"),
	WeakPointCrit UMETA(DisplayName="Weak Point Crit"),
	ArmorDeflected UMETA(DisplayName="Armor Deflected")
};

/**
 * Reusable combat target metadata component attachable to enemies, drones, or bosses.
 * Controls grapple attachment behavior, melee bounce eligibility, and hit-zone damage multipliers.
 */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class ASCENSION_API UCombatTargetComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombatTargetComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CombatTarget|Grapple")
	bool bCanBeGrappled = true;

	/** Optional component override used as the live grapple anchor on moving targets. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CombatTarget|Grapple")
	TObjectPtr<USceneComponent> GrappleAttachComponent = nullptr;

	/** Optional socket override queried on GrappleAttachComponent (or owner mesh) for live grapple anchor tracking. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CombatTarget|Grapple")
	FName GrappleSocketName = NAME_None;

	/** Local offset applied relative to GrappleAttachComponent when resolving the live grapple attach point. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CombatTarget|Grapple")
	FVector GrappleLocalOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CombatTarget|Melee")
	bool bGrantsMeleeBounce = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CombatTarget|Damage")
	FName WeakPointTag = FName(TEXT("WeakPoint"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CombatTarget|Damage", meta=(ClampMin="0.0"))
	float WeakPointDamageMultiplier = 2.0f;

	/** Optional secondary tag on weak-point components (e.g. boss top core) using HighValueWeakPointDamageMultiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CombatTarget|Damage")
	FName HighValueWeakPointTag = FName(TEXT("HighWeakPoint"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CombatTarget|Damage", meta=(ClampMin="0.0"))
	float HighValueWeakPointDamageMultiplier = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CombatTarget|Damage")
	FName ArmorPlateTag = FName(TEXT("ArmorPlate"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CombatTarget|Damage", meta=(ClampMin="0.0"))
	float ArmorDamageMultiplier = 0.1f;

	/** Optional inner weak-point component tested along hit traces when an outer collision capsule/sphere intercepts first. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CombatTarget|Damage")
	TObjectPtr<UPrimitiveComponent> WeakPointCoreComponent = nullptr;

	/** Fallback weak-point sphere radius used when WeakPointCoreComponent has NoCollision enabled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CombatTarget|Damage", meta=(ClampMin="0.0", Units="cm"))
	float WeakPointCoreFallbackRadius = 30.0f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadWrite, Category="CombatTarget|State")
	bool bIsDead = false;

	UFUNCTION(BlueprintPure, Category="CombatTarget|Grapple")
	FVector GetGrappleAttachWorldLocation(const FVector& FallbackWorldPoint) const;

	UFUNCTION(BlueprintPure, Category="CombatTarget|Damage")
	ECombatHitResult EvaluateHitComponent(const UPrimitiveComponent* HitComp, float& OutDamageMultiplier) const;

	UFUNCTION(BlueprintPure, Category="CombatTarget|Damage")
	ECombatHitResult EvaluateHit(const FHitResult& Hit, float& OutDamageMultiplier) const;

	UFUNCTION(BlueprintPure, Category="CombatTarget|State")
	bool IsTargetDead() const;

	UFUNCTION(BlueprintCallable, Category="CombatTarget|State")
	void MarkDead(bool bDead = true) { bIsDead = bDead; }
};
