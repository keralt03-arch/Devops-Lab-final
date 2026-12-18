// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "SkyDroneEnemy.generated.h"

class AController;
class UAudioComponent;
class UCombatTargetComponent;
class UMaterialInstanceDynamic;
class UNiagaraComponent;
class UNiagaraSystem;
class USceneComponent;
class USoundBase;
class USphereComponent;
class UStaticMeshComponent;
struct FDamageEvent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSkyDroneDestroyedSignature, ASkyDroneEnemy*, DestroyedDrone);

/**
 * Grappleable aerial drone enemy designed for moving-target grapple tracking,
 * weak-point precision shooting, and mid-air grapple -> melee -> boost-up chains.
 */
UCLASS(Blueprintable)
class ASCENSION_API ASkyDroneEnemy : public AActor
{
	GENERATED_BODY()

public:
	ASkyDroneEnemy();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	UFUNCTION(BlueprintCallable, Category="SkyDrone|State")
	void ResetDrone();

	UFUNCTION(BlueprintPure, Category="SkyDrone|State")
	float GetCurrentHealth() const { return CurrentHealth; }

	UFUNCTION(BlueprintPure, Category="SkyDrone|State")
	float GetMaxHealth() const { return MaxHealth; }

	UFUNCTION(BlueprintPure, Category="SkyDrone|State")
	bool IsDead() const { return bIsDead; }

	UFUNCTION(BlueprintPure, Category="SkyDrone|Combat")
	UCombatTargetComponent* GetCombatTargetComponent() const { return CombatTargetComp.Get(); }

	UPROPERTY(BlueprintAssignable, Category="SkyDrone|Events")
	FOnSkyDroneDestroyedSignature OnDroneDestroyed;

	// --- Tuning ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|Health", meta=(ClampMin="1.0"))
	float MaxHealth = 60.0f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="SkyDrone|Health")
	float CurrentHealth = 60.0f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="SkyDrone|Health")
	bool bIsDead = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|Damage", meta=(ClampMin="0.1"))
	float ThrownWeaponDamageMultiplier = 2.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|Hover", meta=(ClampMin="0.0", Units="cm"))
	float HoverAmplitude = 22.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|Hover", meta=(ClampMin="0.0"))
	float HoverSpeed = 2.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|Hover")
	float HoverPhaseOffset = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|Patrol")
	bool bEnablePatrol = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|Patrol", meta=(EditCondition="bEnablePatrol"))
	FVector PatrolOffset = FVector(0.0f, 450.0f, 0.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|Patrol", meta=(ClampMin="0.0", EditCondition="bEnablePatrol"))
	float PatrolSpeed = 1.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|Patrol", meta=(EditCondition="bEnablePatrol"))
	bool bPatrolSymmetricAroundSpawn = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|Respawn")
	bool bAutoRespawn = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|Respawn", meta=(ClampMin="0.1", Units="s", EditCondition="bAutoRespawn"))
	float RespawnDelay = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|Respawn")
	bool bDestroyOnPlayerRespawnIfNonRespawning = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|VFX")
	float BaseGlowIntensity = 2.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|VFX", meta=(ClampMin="0.01", Units="s"))
	float HitFlashDuration = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|VFX")
	TObjectPtr<UNiagaraSystem> DeathVFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|VFX")
	TObjectPtr<UNiagaraSystem> ThrusterPlumeVFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|VFX")
	TObjectPtr<UNiagaraSystem> CritFlareVFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|VFX")
	TObjectPtr<UNiagaraSystem> SpawnPulseVFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|Audio")
	TObjectPtr<USoundBase> HitSFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|Audio")
	TObjectPtr<USoundBase> DeathSFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SkyDrone|Audio")
	TObjectPtr<USoundBase> HoverHumSFX = nullptr;

protected:
	void HandleDroneDestroyed(AController* KillerController, AActor* DamageCauser);

	UFUNCTION()
	void HandlePlayerRespawned();

	void UpdateVisualFeedback(float DeltaTime);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SkyDrone|Components")
	TObjectPtr<USphereComponent> CollisionSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SkyDrone|Components")
	TObjectPtr<USceneComponent> VisualPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SkyDrone|Components")
	TObjectPtr<UStaticMeshComponent> ChassisMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SkyDrone|Components")
	TObjectPtr<UStaticMeshComponent> LeftNacelleMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SkyDrone|Components")
	TObjectPtr<UStaticMeshComponent> RightNacelleMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SkyDrone|Components")
	TObjectPtr<UStaticMeshComponent> ThrusterRingMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SkyDrone|Components")
	TObjectPtr<UStaticMeshComponent> WeakPointCoreMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SkyDrone|Components")
	TObjectPtr<UCombatTargetComponent> CombatTargetComp;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> LeftThrusterVFXComp = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> RightThrusterVFXComp = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> HoverHumAudioComp = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CoreMID = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RingMID = nullptr;

private:
	FVector SpawnAnchorLocation = FVector::ZeroVector;
	bool bHasCapturedSpawnAnchor = false;
	float MovementElapsed = 0.0f;
	float HitFlashRemaining = 0.0f;
	bool bHasCompletedInitialSpawn = false;
	FTimerHandle RespawnTimerHandle;
};
