// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "WeaponConfigDataAsset.generated.h"

class AActor;
class UAnimMontage;
class UNiagaraSystem;
class USkeletalMesh;
class USoundBase;
class UStaticMesh;

UENUM(BlueprintType)
enum class EWeaponFireMode : uint8
{
	SemiAuto UMETA(DisplayName = "Semi-Auto"),
	FullAuto UMETA(DisplayName = "Full-Auto"),
	Burst    UMETA(DisplayName = "Burst")
};

/**
 * Data-driven weapon tuning asset supporting Assault Rifles, Shotguns, SMGs,
 * Burst Rifles, and Recoil-Boost Cannons without creating new C++ subclasses.
 */
UCLASS(BlueprintType)
class ASCENSION_API UWeaponConfigDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// --- Identity & Visuals ---

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Visuals")
	FText WeaponName = FText::FromString(TEXT("Weapon"));

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Visuals")
	TObjectPtr<UStaticMesh> StaticMesh = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Visuals")
	TObjectPtr<USkeletalMesh> SkeletalMesh = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Visuals")
	FName MuzzleSocketName = TEXT("Muzzle");

	/** Fallback offset relative to the active mesh when MuzzleSocketName does not exist. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Visuals")
	FVector MuzzleLocalOffset = FVector(0.0f, 52.0f, 10.0f);

	/** Local offset and rotation applied relative to the character's right-hand hold point. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Visuals")
	FTransform HandEquipOffset = FTransform::Identity;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Animation")
	TObjectPtr<UAnimMontage> FireMontage = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Animation")
	TObjectPtr<UAnimMontage> ReloadMontage = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Animation")
	TObjectPtr<UAnimMontage> EquipMontage = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|VFX")
	TObjectPtr<UNiagaraSystem> MuzzleFlashVFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|VFX")
	TObjectPtr<UNiagaraSystem> ImpactVFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|VFX")
	TObjectPtr<UNiagaraSystem> TracerVFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|VFX")
	TObjectPtr<UNiagaraSystem> ShellEjectVFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|VFX")
	TObjectPtr<UNiagaraSystem> BoostBlastVFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|VFX")
	TObjectPtr<UNiagaraSystem> ReloadVFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|VFX")
	TObjectPtr<UNiagaraSystem> ThrownTrailVFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Audio")
	TObjectPtr<USoundBase> FireSFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Audio")
	TObjectPtr<USoundBase> BoostWhooshSFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Audio")
	TObjectPtr<USoundBase> ReloadSFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Audio")
	TObjectPtr<USoundBase> ReloadMagOutSFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Audio")
	TObjectPtr<USoundBase> EmptyClickSFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Audio")
	TObjectPtr<USoundBase> PickupSFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Audio")
	TObjectPtr<USoundBase> ThrowSFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Audio")
	TObjectPtr<USoundBase> ThrowImpactSFX = nullptr;

	// --- Firing & Ballistics ---

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Firing")
	EWeaponFireMode FireMode = EWeaponFireMode::SemiAuto;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Firing", meta=(ClampMin="1", EditCondition="FireMode == EWeaponFireMode::Burst"))
	int32 BurstCount = 3;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Firing", meta=(ClampMin="0.01", Units="s", EditCondition="FireMode == EWeaponFireMode::Burst"))
	float BurstShotInterval = 0.07f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Firing", meta=(ClampMin="1.0"))
	float FireRateRPM = 600.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Firing", meta=(ClampMin="1"))
	int32 PelletsPerShot = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Firing", meta=(ClampMin="0.0", ClampMax="45.0", Units="deg"))
	float SpreadAngleDeg = 1.25f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Firing", meta=(ClampMin="0.1"))
	float AirborneSpreadMultiplier = 1.25f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Firing", meta=(ClampMin="0.0"))
	float DamagePerPellet = 22.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Firing", meta=(ClampMin="100.0", Units="cm"))
	float MaxRange = 12000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Firing", meta=(ClampMin="0.0"))
	float HitPhysicsImpulse = 18000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Firing")
	bool bUseProjectile = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Firing", meta=(EditCondition="bUseProjectile"))
	TSubclassOf<AActor> ProjectileClass;

	// --- Ammo & Reloading ---

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Ammo", meta=(ClampMin="1"))
	int32 MagazineSize = 30;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Ammo", meta=(ClampMin="0"))
	int32 MaxReserveAmmo = 120;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Ammo", meta=(ClampMin="0.1", Units="s"))
	float ReloadDuration = 1.8f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Ammo")
	bool bAutoReloadOnEmpty = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Ammo")
	bool bInfiniteReserveAmmo = false;

	// --- Camera Recoil, Procedural Kick & Procedural Reload ---

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Recoil", meta=(ClampMin="0.0"))
	float CameraRecoilPitch = 1.15f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Recoil")
	float CameraRecoilYawMin = -0.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Recoil")
	float CameraRecoilYawMax = 0.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Recoil", meta=(ClampMin="0.1"))
	float CameraRecoilRecoverySpeed = 10.0f;

	/** Local camera-space kickback offset applied per shot (X negative = back toward camera). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Recoil")
	FVector ProceduralKickbackOffset = FVector(-6.0f, 0.0f, 1.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Recoil", meta=(ClampMin="0.0"))
	float ProceduralKickbackPitch = 4.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Recoil", meta=(ClampMin="0.1"))
	float ProceduralKickbackRecoverySpeed = 16.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|ReloadFeel")
	FVector ProceduralReloadDipOffset = FVector(0.0f, -4.0f, -14.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|ReloadFeel")
	float ProceduralReloadRollAngle = -28.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Feel", meta=(ClampMin="0.0"))
	float WeaponSwayAmount = 1.8f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Feel", meta=(ClampMin="0.0"))
	float MovementBobAmplitude = 1.2f;

	// --- Physics Recoil Knockback (Movement / Recoil Boosting) ---

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|RecoilBoost", meta=(ClampMin="0.0"))
	float SelfKnockbackImpulse = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|RecoilBoost", meta=(ClampMin="0.1"))
	float AirborneKnockbackMultiplier = 1.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|RecoilBoost")
	bool bCancelDownwardVelocityOnAirBoost = true;

	/** Minimum upward Z launch when grounded recoil exceeds the threshold so floor friction does not stall the boost. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|RecoilBoost", meta=(ClampMin="0.0"))
	float GroundKnockbackMinUpwardZ = 240.0f;

	/** Brief low-friction window after heavy recoil while grounded so recoil boosts slide/launch smoothly. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|RecoilBoost", meta=(ClampMin="0.0", Units="s"))
	float GroundFrictionBypassTime = 0.14f;

	/** Minimum SelfKnockbackImpulse needed on ground before GroundKnockbackMinUpwardZ & friction bypass activate. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|RecoilBoost", meta=(ClampMin="0.0"))
	float GroundKnockbackThreshold = 350.0f;

	// --- Thrown Impact ---

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Throw", meta=(ClampMin="0.0"))
	float MinThrowImpactSpeed = 450.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Throw", meta=(ClampMin="0.0"))
	float ThrowImpactDamage = 25.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Throw", meta=(ClampMin="0.0"))
	float ThrowImpactPhysicsImpulse = 15000.0f;

	float GetSecondsBetweenShots() const;
};
