// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeaponConfigDataAsset.h"
#include "WeaponBase.generated.h"

class AController;
class UBoxComponent;
class UNiagaraComponent;
class UPrimitiveComponent;
class USceneComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UWeaponSwapComponent;

/**
 * Modular, data-driven weapon actor usable both as a world pickup/thrown prop
 * and as the equipped first-person weapon attached to AAscensionCharacter.
 */
UCLASS(Blueprintable)
class ASCENSION_API AWeaponBase : public AActor
{
	GENERATED_BODY()

public:
	AWeaponBase();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon")
	TObjectPtr<UWeaponConfigDataAsset> WeaponConfig = nullptr;

	UFUNCTION(BlueprintCallable, Category="Weapon")
	void SetWeaponConfig(UWeaponConfigDataAsset* NewConfig, bool bResetAmmo = true);

	UFUNCTION(BlueprintPure, Category="Weapon")
	UWeaponConfigDataAsset* GetWeaponConfig() const { return WeaponConfig.Get(); }

	UFUNCTION(BlueprintPure, Category="Weapon")
	int32 GetCurrentAmmo() const { return CurrentAmmo; }

	UFUNCTION(BlueprintPure, Category="Weapon")
	int32 GetReserveAmmo() const { return ReserveAmmo; }

	UFUNCTION(BlueprintPure, Category="Weapon")
	int32 GetMagazineSize() const;

	UFUNCTION(BlueprintPure, Category="Weapon")
	bool IsHeld() const { return bIsHeld; }

	UFUNCTION(BlueprintPure, Category="Weapon")
	bool IsPickingUp() const { return bIsPickingUp; }

	UFUNCTION(BlueprintPure, Category="Weapon")
	bool CanBePickedUpBy(const AActor* Picker) const;

	UFUNCTION(BlueprintPure, Category="Weapon")
	FText GetDisplayName() const;

	UFUNCTION(BlueprintPure, Category="Weapon")
	FTransform GetMuzzleWorldTransform() const;

	void SetOwningSwapComponent(UWeaponSwapComponent* InSwapComp);

	/** Prepares the actor for smooth world-space pickup interpolation toward the player's hand. */
	void PrepareForPickup();

	/** Attaches the weapon to the player's hand socket/scene point once pickup interpolation completes. */
	void FinalizeEquip(USceneComponent* AttachParent);

	/** Detaches, enables physics, ignores the thrower briefly, and launches forward. */
	void LaunchAsThrown(AActor* Thrower, const FVector& LinearVelocity, const FVector& AngularVelocityDeg);

	void StartFire();
	void StopFire();

	bool CanReload() const;
	bool ApplyReloadAmmo();
	void CancelFiringState();

	bool IsWeaponDebugEnabled() const;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void RefreshVisualAndBounds();
	void InitializeAmmoFromConfig();
	bool TryExecuteSingleShot();
	void HandleBurstTick();
	void HandleFullAutoTick();
	void ClearFireTimers();
	void ClearThrowIgnore();
	void StopThrownTrail();
	void PlaySoundSafe(USoundBase* Sound, const FVector& Location, float VolumeMult = 1.0f, float PitchMult = 1.0f) const;

	UFUNCTION()
	void HandleCollisionHit(
		UPrimitiveComponent* HitComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		FVector NormalImpulse,
		const FHitResult& Hit);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Weapon|Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UBoxComponent> CollisionBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Weapon|Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UStaticMeshComponent> StaticMeshComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Weapon|Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<USkeletalMeshComponent> SkeletalMeshComp;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> ActiveThrownTrailComp = nullptr;

	TWeakObjectPtr<UWeaponSwapComponent> OwningSwapComp;
	TWeakObjectPtr<AActor> ThrowerActor;

	bool bAmmoInitialized = false;
	bool bIsHeld = false;
	bool bIsPickingUp = false;
	bool bTriggerHeld = false;
	bool bWaitingForTriggerRelease = false;
	bool bCanDealThrowDamage = false;

	int32 CurrentAmmo = 0;
	int32 ReserveAmmo = 0;
	int32 BurstShotsRemaining = 0;

	double NextAllowedFireTime = 0.0;
	double LastEmptyClickTime = -10.0;
	double ThrowIgnoreEndTime = -10.0;

	FTimerHandle AutoFireTimerHandle;
	FTimerHandle BurstTimerHandle;
	FTimerHandle ThrowIgnoreTimerHandle;
};
