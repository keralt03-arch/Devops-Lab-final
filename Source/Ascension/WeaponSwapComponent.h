// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WeaponSwapComponent.generated.h"

class AWeaponBase;
class UAnimMontage;
class USceneComponent;
class USoundBase;
class UWeaponConfigDataAsset;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLootPromptChanged, AWeaponBase*, TargetWeapon, FText, WeaponName);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWeaponEquipped, AWeaponBase*, Weapon);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWeaponThrown, AWeaponBase*, Weapon);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnWeaponAmmoChanged, int32, CurrentAmmo, int32, ReserveAmmo, int32, MagazineSize);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWeaponReloadStateChanged, bool, bIsReloading, float, ReloadDuration);

/**
 * Manages weapon pickup detection, animated equip interpolation, throwing,
 * reloading (montage + procedural fallback), procedural sway/bob/kickback,
 * camera recoil recovery, and parkour recoil boosting.
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class ASCENSION_API UWeaponSwapComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWeaponSwapComponent();

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="WeaponSwap|Pickup", meta=(ClampMin="50.0", Units="cm"))
	float PickupRange = 250.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="WeaponSwap|Pickup", meta=(ClampMin="1.0", Units="cm"))
	float PickupSphereRadius = 24.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="WeaponSwap|Pickup", meta=(ClampMin="0.05", Units="s"))
	float PickupAnimDuration = 0.20f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="WeaponSwap|Pickup", meta=(ClampMin="0.0", Units="cm"))
	float PickupArcHeight = 14.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="WeaponSwap|Throw", meta=(ClampMin="50.0"))
	float ThrowForce = 1050.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="WeaponSwap|Throw", meta=(ClampMin="0.0"))
	float ThrowSpinSpeedDeg = 540.0f;

	UPROPERTY(BlueprintAssignable, Category="WeaponSwap|Events")
	FOnLootPromptChanged OnLootPromptChanged;

	UPROPERTY(BlueprintAssignable, Category="WeaponSwap|Events")
	FOnWeaponEquipped OnWeaponEquipped;

	UPROPERTY(BlueprintAssignable, Category="WeaponSwap|Events")
	FOnWeaponThrown OnWeaponThrown;

	UPROPERTY(BlueprintAssignable, Category="WeaponSwap|Events")
	FOnWeaponAmmoChanged OnAmmoChanged;

	UPROPERTY(BlueprintAssignable, Category="WeaponSwap|Events")
	FOnWeaponReloadStateChanged OnReloadStateChanged;

	void SetWeaponHoldPoint(USceneComponent* InWeaponHoldPoint);

	UFUNCTION(BlueprintCallable, Category="WeaponSwap")
	void HandleInteractPressed();

	UFUNCTION(BlueprintCallable, Category="WeaponSwap")
	void HandleFirePressed();

	UFUNCTION(BlueprintCallable, Category="WeaponSwap")
	void HandleFireReleased();

	UFUNCTION(BlueprintCallable, Category="WeaponSwap")
	void HandleReloadPressed();

	UFUNCTION(BlueprintCallable, Category="WeaponSwap")
	void HandleThrowPressed();

	/** Feeds look input into procedural weapon sway. */
	void AddLookInput(float YawInput, float PitchInput);

	/** Adds a snappy procedural forward melee punch to the held weapon without cancelling reload. */
	void TriggerMeleePunch();

	/** Cancels active firing/reload timers cleanly when the player dies. */
	void CancelActiveActionsForDeath();

	/** Invoked by AWeaponBase whenever a shot completes. */
	void NotifyWeaponFired(const UWeaponConfigDataAsset* Config, const FVector& AimForward);

	/** Broadcasts current ammo counts to HUD/UI listeners. */
	void BroadcastAmmoState() const;

	UFUNCTION(BlueprintPure, Category="WeaponSwap")
	AWeaponBase* GetCurrentWeapon() const { return CurrentWeapon.Get(); }

	UFUNCTION(BlueprintPure, Category="WeaponSwap")
	AWeaponBase* GetHighlightedLootWeapon() const { return HighlightedLootWeapon.Get(); }

	UFUNCTION(BlueprintPure, Category="WeaponSwap")
	bool IsAnimatingPickup() const { return bIsAnimatingPickup; }

	UFUNCTION(BlueprintPure, Category="WeaponSwap")
	bool IsReloading() const { return bIsReloading; }

	UFUNCTION(BlueprintCallable, Category="WeaponSwap|Debug")
	void SetDebugEnabled(bool bEnabled) { bDebugEnabled = bEnabled; }

	UFUNCTION(BlueprintPure, Category="WeaponSwap|Debug")
	bool IsDebugEnabled() const { return bDebugEnabled; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void UpdateLootDetection();
	void StartPickup(AWeaponBase* TargetWeapon);
	void UpdatePickupAnimation(float DeltaTime);
	void FinalizePendingPickup();
	void ThrowActiveWeapon(AWeaponBase* WeaponToThrow, bool bWasCurrent);
	void CancelReload(bool bStopMontage = true);
	void FinishReload();
	void UpdateReloadState(float DeltaTime);
	void UpdateProceduralTransforms(float DeltaTime);
	void UpdateCameraRecoilRecovery(float DeltaTime);
	FTransform GetDesiredEquippedWorldTransform(const UWeaponConfigDataAsset* Config) const;
	bool GetPlayerView(FVector& OutLocation, FRotator& OutRotation) const;
	void PlayMontageSafe(UAnimMontage* Montage) const;
	void PlaySoundAtOwnerSafe(USoundBase* Sound) const;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> WeaponHoldPoint = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<AWeaponBase> CurrentWeapon = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<AWeaponBase> PendingPickupWeapon = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<AWeaponBase> HighlightedLootWeapon = nullptr;

	FTransform PickupStartTransform = FTransform::Identity;
	float PickupAnimElapsed = 0.0f;
	bool bIsAnimatingPickup = false;

	bool bIsReloading = false;
	float ReloadElapsed = 0.0f;
	float ActiveReloadDuration = 1.0f;
	bool bUseProceduralReload = false;

	FVector CurrentKickOffset = FVector::ZeroVector;
	float CurrentKickPitch = 0.0f;

	FVector CurrentMeleeOffset = FVector::ZeroVector;
	FRotator CurrentMeleeRotation = FRotator::ZeroRotator;

	FVector2D PendingLookInput = FVector2D::ZeroVector;
	FVector2D SmoothedSway = FVector2D::ZeroVector;
	float BobElapsed = 0.0f;

	/** Cumulative camera pitch/yaw added by weapon recoil that has not yet recovered. */
	float PendingRecoilPitch = 0.0f;
	float PendingRecoilYaw = 0.0f;

	bool bDebugEnabled = false;

	FTimerHandle ReloadTimerHandle;
};
