// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "ParkourMovementComponent.h"
#include "AscensionCharacter.generated.h"

class AActor;
class AController;
struct FDamageEvent;
class UInputComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class USceneComponent;
class USkeletalMeshComponent;
class USoundBase;
class UStaticMeshComponent;
class UCameraComponent;
class UInputAction;
class UWeaponSwapComponent;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPlayerHealthChangedSignature, float, CurrentHealth, float, MaxHealth);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPlayerDamagedSignature, float, DamageAmount, AActor*, DamageCauser);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPlayerRespawnedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPlayerDiedSignature);

/**
 *  A basic first person character
 */
UCLASS(abstract)
class AAscensionCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Pawn mesh: first person view (arms; seen only by self) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<USkeletalMeshComponent> FirstPersonMesh;

	/** First person camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
   TObjectPtr<UCameraComponent> FirstPersonCameraComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UParkourMovementComponent> ParkourComp;

	/** Minimal blank placeholder capsule silhouette until a custom player model is added. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UStaticMeshComponent> BlankCapsuleMesh;

	/** Translucent glowing orange strip shown while extending and grappling toward a target */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UInstancedStaticMeshComponent> GrappleRopeMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<USceneComponent> WeaponHoldPoint;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UWeaponSwapComponent> WeaponSwapComp;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> GrappleRopeMID;

protected:

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
   TObjectPtr<UInputAction> JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
   TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditAnywhere, Category="Input")
   // TODO: Assign IA_Slide in the character Blueprint.
	TObjectPtr<UInputAction> SlideAction;

	UPROPERTY(EditAnywhere, Category="Input")
 // TODO: Assign IA_Grapple in the character Blueprint.
	TObjectPtr<UInputAction> GrappleAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
 TObjectPtr<UInputAction> LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	TObjectPtr<UInputAction> MouseLookAction;

	UPROPERTY(EditAnywhere, Category ="Input")
	TObjectPtr<UInputAction> WeaponFireAction;

	UPROPERTY(EditAnywhere, Category ="Input")
	TObjectPtr<UInputAction> ReloadAction;

	UPROPERTY(EditAnywhere, Category ="Input")
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(EditAnywhere, Category ="Input")
	TObjectPtr<UInputAction> ThrowWeaponAction;

	UPROPERTY(EditAnywhere, Category ="Input")
	TObjectPtr<UInputAction> MeleeAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Combat|Health", meta=(ClampMin="1.0"))
	float MaxHealth = 100.0f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Combat|Health")
	float CurrentHealth = 100.0f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Combat|Health")
	bool bIsDead = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Combat|Health", meta=(ClampMin="0.0", Units="s"))
	float DamageInvulnerabilityDuration = 0.25f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Combat|Health", meta=(ClampMin="0.1", Units="s"))
	float RespawnDelay = 1.1f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Combat|Respawn")
	FTransform LastCheckpointTransform = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Debug")
	bool bGodMode = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Combat|Audio")
	TObjectPtr<USoundBase> MeleeWhooshSFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Combat|Audio")
	TObjectPtr<USoundBase> MeleeImpactSFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Combat|Audio")
	TObjectPtr<USoundBase> GrappleConnectSFX = nullptr;
	
public:
  AAscensionCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

protected:

	/** Called from Input Actions for movement input */
	void MoveInput(const FInputActionValue& Value);

	/** Called from Input Actions for looking input */
	void LookInput(const FInputActionValue& Value);

	/** Handles aim inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoAim(float Yaw, float Pitch);

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles jump start inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump end inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

 public:
	void ToggleParkourDebug();
	void ApplyCameraRollTilt(EWallRunSide Side);
	void ClearCameraRollTilt();

	UFUNCTION(BlueprintPure, Category="Parkour")
	bool IsWallRunning() const;

	UFUNCTION(BlueprintPure, Category="Parkour")
	bool IsSliding() const;

	UFUNCTION(BlueprintPure, Category="Parkour")
	bool IsWallClimbing() const;

	UFUNCTION(BlueprintPure, Category="Parkour")
	bool IsGrappling() const;

	UFUNCTION(BlueprintPure, Category="Parkour")
	float GetCurrentSpeed2D() const;

	UFUNCTION(BlueprintPure, Category="Parkour")
	FString GetMovementStateDebugString() const;

	UFUNCTION(BlueprintPure, Category="Weapon")
	UWeaponSwapComponent* GetWeaponSwapComponent() const { return WeaponSwapComp.Get(); }

	UFUNCTION(BlueprintPure, Category="Weapon")
	USceneComponent* GetWeaponHoldPoint() const { return WeaponHoldPoint.Get(); }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Parkour|Debug")
	bool bShowParkourDebug = false;

	UPROPERTY(BlueprintAssignable, Category="Combat|Events")
	FOnPlayerHealthChangedSignature OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category="Combat|Events")
	FOnPlayerDamagedSignature OnPlayerDamaged;

	UPROPERTY(BlueprintAssignable, Category="Combat|Events")
	FOnPlayerRespawnedSignature OnPlayerRespawned;

	UPROPERTY(BlueprintAssignable, Category="Combat|Events")
	FOnPlayerDiedSignature OnPlayerDied;

	UFUNCTION(BlueprintCallable, Category="Combat|Respawn")
	void SetCheckpointTransform(const FTransform& NewTransform);

	UFUNCTION(BlueprintCallable, Category="Combat|Health")
	void RespawnAtCheckpoint();

	UFUNCTION(BlueprintPure, Category="Combat|Health")
	float GetCurrentHealth() const { return CurrentHealth; }

	UFUNCTION(BlueprintPure, Category="Combat|Health")
	float GetMaxHealth() const { return MaxHealth; }

	UFUNCTION(BlueprintPure, Category="Combat|Health")
	bool IsDead() const { return bIsDead; }

	UFUNCTION(BlueprintPure, Category="Combat|Health")
	bool IsGodModeEnabled() const { return bGodMode; }

	void ToggleGodMode();

	UFUNCTION(BlueprintCallable, Category="Combat|Cinematic")
	void SetBossCinematicState(bool bActive, AActor* FocusTarget = nullptr);

	UFUNCTION(BlueprintPure, Category="Combat|Cinematic")
	bool IsInBossCinematic() const { return bInBossCinematic; }

	UFUNCTION(BlueprintCallable, Category="Camera|Juice")
	void TriggerCameraShake(float AmplitudeDeg = 1.5f, float DurationSeconds = 0.28f);

	UFUNCTION(BlueprintCallable, Category="Camera|Juice")
	void TriggerFOVImpulse(float DeltaFOV = 4.5f);

protected:
	UFUNCTION()
	void HandleWallRunStarted(EWallRunSide Side);

	UFUNCTION()
	void HandleWallRunEnded();

	UFUNCTION()
	void HandleGrappleStarted(FVector Target);

    void SlideInputStarted();
	void SlideInputEnded();
 void SprintInputStarted();
	void SprintInputEnded();
	void GrappleInputStarted();
	void GrappleInputEnded();
	void WeaponFireStarted();
	void WeaponFireEnded();
	void WeaponReloadStarted();
	void WeaponInteractStarted();
	void WeaponThrowStarted();
	void MeleeInputStarted();
	void SkipBossCinematicInput();
	void HandlePlayerDeath();
	void TriggerHitstop(float DurationSeconds);
	void ClearHitstop();
	void UpdateGrappleRopeVisual();

  FVector CameraBaseRelativeLocation = FVector::ZeroVector;
  FRotator SmoothedCameraOffsetRotation = FRotator::ZeroRotator;
	FRotator CameraPunchRotation = FRotator::ZeroRotator;
	float TargetCameraRoll = 0.0f;
	float SmoothedFieldOfView = 70.0f;
	double DamageInvulnerabilityEndTime = -100.0;
	double NextAllowedMeleeTime = -100.0;
	double HitstopEndRealTime = 0.0;
	FTimerHandle RespawnTimerHandle;
	FTSTicker::FDelegateHandle HitstopTickerHandle;
	bool bInBossCinematic = false;
	TWeakObjectPtr<AActor> CinematicFocusActor;
	float CameraShakeAmplitude = 0.0f;
	float CameraShakeRemaining = 0.0f;
	float CameraShakeDuration = 0.0f;
	float FOVImpulseOffset = 0.0f;

protected:

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;
	

public:

	/** Returns the first person mesh **/
  USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh.Get(); }

	/** Returns first person camera component **/
  UCameraComponent* GetFirstPersonCameraComponent() const { return FirstPersonCameraComponent.Get(); }

	UParkourMovementComponent* GetParkourMovementComponent() const { return ParkourComp.Get(); }

};

