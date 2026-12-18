// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ParkourConfigDataAsset.h"
#include "ParkourMovementComponent.generated.h"

class AActor;
class ACharacter;
class UPrimitiveComponent;
class USceneComponent;
struct FHitResult;

UENUM(BlueprintType)
enum class ECustomMovementMode : uint8
{
    CMOVE_None UMETA(DisplayName="None"),
    CMOVE_Slide UMETA(DisplayName="Slide"),
    CMOVE_WallRun UMETA(DisplayName="Wall Run"),
    CMOVE_WallClimb UMETA(DisplayName="Wall Climb"),
    CMOVE_Grapple UMETA(DisplayName="Grapple")
};

UENUM(BlueprintType)
enum class EWallRunSide : uint8
{
    Left,
    Right
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FParkourWallRunStartedSignature, EWallRunSide, Side);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FParkourWallRunEndedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FParkourGrappleStartedSignature, FVector, Target);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FParkourGrappleEndedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FParkourGrappleFailedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FParkourGrappleCastSignature, FVector, StartLocation, FVector, TargetLocation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FParkourJumpExecutedSignature, bool, bIsAirJump, FVector, JumpLocation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FParkourSlideStartedSignature, FVector, SlideLocation, float, EntrySpeed);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FParkourSlideEndedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FParkourMantleExecutedSignature, FVector, LedgeLocation);

UCLASS(ClassGroup=(Movement), meta=(BlueprintSpawnableComponent))
class ASCENSION_API UParkourMovementComponent : public UCharacterMovementComponent
{
    GENERATED_BODY()

public:
    UParkourMovementComponent();

  // TODO: Assign DA_ParkourConfig in the character Blueprint.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Parkour")
    TObjectPtr<UParkourConfigDataAsset> ParkourConfig = nullptr;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Parkour", meta=(ShowOnlyInnerProperties))
    FParkourTuning FallbackTuning;

    UPROPERTY(BlueprintAssignable, Category="Parkour|Wall Run")
    FParkourWallRunStartedSignature OnWallRunStarted;

    UPROPERTY(BlueprintAssignable, Category="Parkour|Wall Run")
    FParkourWallRunEndedSignature OnWallRunEnded;

    UPROPERTY(BlueprintAssignable, Category="Parkour|Grapple")
    FParkourGrappleStartedSignature OnGrappleStarted;

    UPROPERTY(BlueprintAssignable, Category="Parkour|Grapple")
    FParkourGrappleEndedSignature OnGrappleEnded;

    UPROPERTY(BlueprintAssignable, Category="Parkour|Grapple")
    FParkourGrappleFailedSignature OnGrappleFailed;

    UPROPERTY(BlueprintAssignable, Category="Parkour|Grapple")
    FParkourGrappleCastSignature OnGrappleCast;

    UPROPERTY(BlueprintAssignable, Category="Parkour|Events")
    FParkourJumpExecutedSignature OnJumpExecuted;

    UPROPERTY(BlueprintAssignable, Category="Parkour|Events")
    FParkourSlideStartedSignature OnSlideStarted;

    UPROPERTY(BlueprintAssignable, Category="Parkour|Events")
    FParkourSlideEndedSignature OnSlideEnded;

    UPROPERTY(BlueprintAssignable, Category="Parkour|Events")
    FParkourMantleExecutedSignature OnLedgeMantled;

    const FParkourTuning& GetTuning() const;

    UFUNCTION(BlueprintPure, Category="Parkour")
    bool IsSliding() const;

    UFUNCTION(BlueprintPure, Category="Parkour|Slide")
    bool IsCrouchOrSlideHeld() const;

    UFUNCTION(BlueprintPure, Category="Parkour")
    bool IsSprinting() const;

    UFUNCTION(BlueprintPure, Category="Parkour")
    bool IsWallRunning() const;

    UFUNCTION(BlueprintPure, Category="Parkour")
    bool IsWallClimbing() const;

    UFUNCTION(BlueprintPure, Category="Parkour")
    bool IsGrappling() const;

    UFUNCTION(BlueprintPure, Category="Parkour")
    float GetCurrentSpeed2D() const;

    UFUNCTION(BlueprintPure, Category="Parkour")
    int32 GetRemainingAirJumps() const { return RemainingAirJumps; }

    UFUNCTION(BlueprintPure, Category="Parkour")
    float GetWallClimbRemainingDistance() const;

    UFUNCTION(BlueprintPure, Category="Parkour")
    float GetWallClimbRemainingTime() const;

    UFUNCTION(BlueprintPure, Category="Parkour")
    float GetWallClimbStaminaFraction() const;

    UFUNCTION(BlueprintPure, Category="Parkour|Wall Run")
    EWallRunSide GetCurrentWallRunSide() const { return CurrentWallRunSide; }

    UFUNCTION(BlueprintPure, Category="Parkour|Wall Run")
    FVector GetCurrentWallNormal() const { return WallNormal; }

    UFUNCTION(BlueprintPure, Category="Parkour|Grapple")
    bool GetAimedGrapplePreviewTarget(FVector& OutWorldTarget, float& OutDistanceCm) const;

    UFUNCTION(BlueprintPure, Category="Parkour")
    FString GetMovementStateDebugString() const;

    UFUNCTION(BlueprintPure, Category="Parkour|Grapple")
    bool CanGrappleCurrentAim() const;

    UFUNCTION(BlueprintPure, Category="Parkour|Grapple")
    bool IsGrappleExtending() const { return bGrappleExtending; }

    UFUNCTION(BlueprintPure, Category="Parkour|Grapple")
    float GetGrappleExtendAlpha() const;

    UFUNCTION(BlueprintPure, Category="Parkour|Grapple")
    float GetTimeSinceGrappleConnected() const;

    UFUNCTION(BlueprintPure, Category="Parkour|Grapple")
    FVector GetGrappleTarget() const { return GrappleTarget; }

    UFUNCTION(BlueprintPure, Category="Parkour|Grapple")
    bool IsWithinPostGrappleGrace() const { return PostGrappleGraceTimer > 0.0f; }

    UFUNCTION(BlueprintPure, Category="Parkour|Grapple")
    AActor* GetActiveOrRecentGrappleTargetActor() const;

    UFUNCTION(BlueprintCallable, Category="Parkour|Melee")
    void LaunchFromMeleeBounce(float UpwardBoost, float ForwardBoost);

    UFUNCTION(BlueprintCallable, Category="Parkour")
    void ResetForRespawn();

    void SetSlideInput(bool bHeld);
    void SetSprintInput(bool bHeld) { bSprintInputHeld = bHeld; }
    bool HandleJumpPressed();
 UFUNCTION(BlueprintCallable, Category="Parkour|Grapple")
    void FireGrappleHook();
  UFUNCTION(BlueprintCallable, Category="Parkour|Grapple")
    void ReleaseGrappleHook();
    void SetDebugEnabled(bool bEnabled) { bDebugEnabled = bEnabled; }

    UFUNCTION(BlueprintCallable, Category="Parkour|WeaponBoost")
    void ApplyWeaponRecoilImpulse(
        const FVector& ImpulseDirection,
        float ImpulseMagnitude,
        float AirborneMultiplier,
        bool bCancelDownwardVelocityOnAirBoost,
        float GroundKnockbackMinUpwardZ,
        float GroundFrictionBypassTime,
        float GroundKnockbackThreshold = 350.0f);

    UFUNCTION(BlueprintPure, Category="Parkour|WeaponBoost")
    bool IsRecoilFrictionBypassed() const;

    virtual float GetMaxSpeed() const override;
    virtual float GetMaxBrakingDeceleration() const override;
    virtual bool CanCrouchInCurrentState() const override;
    virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
    virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
    virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;
    virtual void PhysCustom(float DeltaTime, int32 Iterations) override;

protected:
    virtual void BeginPlay() override;

private:
    ECustomMovementMode GetParkourMode() const;
    void SetParkourMode(ECustomMovementMode NewMode);
    float GetBaseGroundMaxSpeed() const;
    bool IsSlopeSurface(const FVector& SurfaceNormal) const;
    bool GetGroundSlopeInfo(FVector& OutFloorNormal, float& OutSlopeSin, FVector& OutDownhillDir3D) const;
    float ComputeSignedSlopeGrade(const FVector& FloorNormal) const;
    bool SweepSlideFloor(float ExtraDistance, FHitResult& OutHit, float& OutBottomGap) const;
    void TryStartSlide(bool bFromAirLanding = false);
    void TryStartSlopeSlide();
    void PhysSlide(float DeltaTime, int32 Iterations);
    void TryEndSlide();
    void ExecuteDoubleJump();
    void TickWallRunTrace(float DeltaTime);
    bool TraceForRunnableWall(EWallRunSide Side, FHitResult& OutHit) const;
    void EngageWallRun(const FHitResult& Hit);
    void PhysWallRun(float DeltaTime, int32 Iterations);
    void DetachWallRun(bool bWallJump);
    void TryStartWallClimb();
    void PhysWallClimb(float DeltaTime, int32 Iterations);
    bool TryLedgeVault(bool bAllowHighReach = false);
    void PhysWallMantle(float DeltaTime);
    void DetachWallClimb(bool bWallJump);
    void PhysGrapple(float DeltaTime, int32 Iterations);
    void CompleteGrappleConnection();
    bool UpdateDynamicGrappleTarget();
    void ReleaseGrappleHookInternal(bool bStartGraceTimer);
    bool TraceGrappleTarget(FHitResult& OutHit, FVector& OutStart, FVector& OutEnd) const;
    bool IsValidGrappleHit(const FHitResult& Hit) const;
    void DrawParkourDebug() const;
    void MoveSwept(const FVector& Delta, float DeltaTime, int32 Iterations);
    void ResetAirJumps();
    float ComputeJumpZForHeight(float TargetHeightCm) const;

    bool bSlideInputHeld = false;
    bool bSlideConsumedForInput = false;
    bool bSprintInputHeld = false;
    bool bClimbLockedUntilLanding = false;
    bool bGrappleExtending = false;
    bool bDebugEnabled = false;
    int32 RemainingAirJumps = 1;
    float CurrentWallClimbDistance = 0.0f;
    float CurrentWallClimbTime = 0.0f;
    float WallRunElapsed = 0.0f;
    float LastSlideStartTime = -1000.0f;
    float LastWallDetachTime = -1000.0f;
    float GrappleExtendElapsed = 0.0f;
    float GrappleExtendDuration = 0.12f;
    float GrappleConnectedTime = -1000.0f;
    float PostGrappleGraceTimer = 0.0f;
    double RecoilFrictionBypassEndTime = -1000.0;
    bool bIsWallMantling = false;
    float WallMantleElapsed = 0.0f;
    float WallMantleDuration = 0.16f;
    FVector WallMantleStartLocation = FVector::ZeroVector;
    FVector WallMantleTargetLocation = FVector::ZeroVector;
    FVector WallMantleExitDirection = FVector::ForwardVector;
    FVector WallNormal = FVector::ZeroVector;
    FVector WallRunDirection = FVector::ZeroVector;
    FVector GrappleTarget = FVector::ZeroVector;
    FVector GrappleLocalOffset = FVector::ZeroVector;
   mutable FVector LastWallTraceStart = FVector::ZeroVector;
    mutable FVector LastWallTraceEnd = FVector::ZeroVector;
    FVector LastGrappleTraceStart = FVector::ZeroVector;
    FVector LastGrappleTraceEnd = FVector::ZeroVector;
    EWallRunSide CurrentWallRunSide = EWallRunSide::Left;
    TWeakObjectPtr<UPrimitiveComponent> CurrentWallComponent;
    TWeakObjectPtr<UPrimitiveComponent> LastDetachedWallComponent;
    TWeakObjectPtr<AActor> GrappleTargetActor;
    TWeakObjectPtr<USceneComponent> GrappleTargetComponent;
    TWeakObjectPtr<AActor> RecentGrappleTargetActor;
};
