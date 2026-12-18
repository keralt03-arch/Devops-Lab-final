// Copyright Epic Games, Inc. All Rights Reserved.

#include "ParkourMovementComponent.h"

#include "AscensionCharacter.h"
#include "AscensionCloudSubsystem.h"
#include "CombatTargetComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"

namespace
{
    constexpr float ParkourMinTickTime = 1.0e-6f;
}

UParkourMovementComponent::UParkourMovementComponent()
{
    GetNavAgentPropertiesRef().bCanCrouch = true;
    SetCrouchedHalfHeight(FallbackTuning.SlideCapsuleHalfHeight);
    MaxWalkSpeed = FallbackTuning.MaxWalkSpeed;
    MaxAcceleration = FallbackTuning.MaxAcceleration;
    AirControl = FallbackTuning.AirControl;
    GravityScale = FallbackTuning.Gravity;
    JumpZVelocity = FMath::Sqrt(2.0f * 980.0f * FMath::Max(0.1f, FallbackTuning.Gravity) * FMath::Max(1.0f, FallbackTuning.FirstJumpHeight));
}

void UParkourMovementComponent::BeginPlay()
{
    Super::BeginPlay();
    GetNavAgentPropertiesRef().bCanCrouch = true;
    const FParkourTuning& Tuning = GetTuning();
    MaxWalkSpeed = Tuning.MaxWalkSpeed;
    MaxAcceleration = Tuning.MaxAcceleration;
    AirControl = Tuning.AirControl;
    GravityScale = Tuning.Gravity;
    JumpZVelocity = ComputeJumpZForHeight(Tuning.FirstJumpHeight);
 SetCrouchedHalfHeight(Tuning.SlideCapsuleHalfHeight);
}

const FParkourTuning& UParkourMovementComponent::GetTuning() const
{
    return ParkourConfig != nullptr ? ParkourConfig->Tuning : FallbackTuning;
}

ECustomMovementMode UParkourMovementComponent::GetParkourMode() const
{
    return static_cast<ECustomMovementMode>(CustomMovementMode);
}

void UParkourMovementComponent::SetParkourMode(ECustomMovementMode NewMode)
{
    SetMovementMode(MOVE_Custom, static_cast<uint8>(NewMode));
}

bool UParkourMovementComponent::IsSliding() const
{
    return MovementMode == MOVE_Custom && GetParkourMode() == ECustomMovementMode::CMOVE_Slide;
}

bool UParkourMovementComponent::IsSprinting() const
{
    // Only allow sprinting while walking or airborne, never while crouching or sliding.
    const bool bAllowedMovementMode = IsMovingOnGround() || IsFalling();
    return bSprintInputHeld && bAllowedMovementMode && !IsCrouching() && !bWantsToCrouch && !IsSliding();
}

bool UParkourMovementComponent::IsWallRunning() const
{
    return MovementMode == MOVE_Custom && GetParkourMode() == ECustomMovementMode::CMOVE_WallRun;
}

bool UParkourMovementComponent::IsWallClimbing() const
{
    return MovementMode == MOVE_Custom && GetParkourMode() == ECustomMovementMode::CMOVE_WallClimb;
}

bool UParkourMovementComponent::IsGrappling() const
{
    return MovementMode == MOVE_Custom && GetParkourMode() == ECustomMovementMode::CMOVE_Grapple;
}

float UParkourMovementComponent::GetCurrentSpeed2D() const
{
    return Velocity.Size2D();
}

float UParkourMovementComponent::GetWallClimbRemainingDistance() const
{
    return FMath::Max(0.0f, GetTuning().MaxWallClimbHeight - CurrentWallClimbDistance);
}

float UParkourMovementComponent::GetWallClimbRemainingTime() const
{
    return FMath::Max(0.0f, GetTuning().MaxWallClimbDuration - CurrentWallClimbTime);
}

float UParkourMovementComponent::GetWallClimbStaminaFraction() const
{
    if (!IsWallClimbing())
    {
        return 1.0f;
    }
    const FParkourTuning& Tuning = GetTuning();
    const float DistFrac = Tuning.MaxWallClimbHeight > KINDA_SMALL_NUMBER
        ? FMath::Clamp(1.0f - (CurrentWallClimbDistance / Tuning.MaxWallClimbHeight), 0.0f, 1.0f)
        : 1.0f;
    const float TimeFrac = Tuning.MaxWallClimbDuration > KINDA_SMALL_NUMBER
        ? FMath::Clamp(1.0f - (CurrentWallClimbTime / Tuning.MaxWallClimbDuration), 0.0f, 1.0f)
        : 1.0f;
    return FMath::Min(DistFrac, TimeFrac);
}

FString UParkourMovementComponent::GetMovementStateDebugString() const
{
    const TCHAR* ModeName = TEXT("Walking");
    if (IsSliding())
    {
        ModeName = TEXT("Slide");
    }
    else if (IsWallRunning())
    {
        ModeName = TEXT("Wall Run");
    }
    else if (IsWallClimbing())
    {
        ModeName = TEXT("Wall Climb");
    }
    else if (IsGrappling())
    {
        ModeName = TEXT("Grapple");
    }
    else if (IsFalling())
    {
        ModeName = TEXT("Falling");
    }

    return FString::Printf(TEXT("%s | Speed %.0f | Air jumps %d | Climb %.0f cm / %.2f s"),
        ModeName, GetCurrentSpeed2D(), RemainingAirJumps, GetWallClimbRemainingDistance(), GetWallClimbRemainingTime());
}

bool UParkourMovementComponent::IsSlopeSurface(const FVector& SurfaceNormal) const
{
    const FVector NormalizedNormal = SurfaceNormal.GetSafeNormal();
    if (NormalizedNormal.Z < GetWalkableFloorZ())
    {
        return false;
    }

    const float MinAngleDeg = FMath::Clamp(GetTuning().MinSlopeAngleDeg, 0.5f, 44.0f);
    const float CosMinAngle = FMath::Cos(FMath::DegreesToRadians(MinAngleDeg));
    return NormalizedNormal.Z < CosMinAngle;
}

bool UParkourMovementComponent::GetGroundSlopeInfo(FVector& OutFloorNormal, float& OutSlopeSin, FVector& OutDownhillDir3D) const
{
    if (!IsMovingOnGround() || !CurrentFloor.IsWalkableFloor())
    {
        OutFloorNormal = FVector::UpVector;
        OutSlopeSin = 0.0f;
        OutDownhillDir3D = FVector::ZeroVector;
        return false;
    }

    const FVector Normal = CurrentFloor.HitResult.ImpactNormal.GetSafeNormal();
    if (!IsSlopeSurface(Normal))
    {
        OutFloorNormal = Normal.IsNearlyZero() ? FVector::UpVector : Normal;
        OutSlopeSin = 0.0f;
        OutDownhillDir3D = FVector::ZeroVector;
        return false;
    }

    OutFloorNormal = Normal;
    OutSlopeSin = FMath::Sqrt(FMath::Max(0.0f, 1.0f - Normal.Z * Normal.Z));
    OutDownhillDir3D = FVector::VectorPlaneProject(FVector(0.0f, 0.0f, -1.0f), Normal).GetSafeNormal();
    return !OutDownhillDir3D.IsNearlyZero();
}

float UParkourMovementComponent::ComputeSignedSlopeGrade(const FVector& FloorNormal) const
{
    FVector MoveHoriz = FVector::ZeroVector;
    if (Velocity.SizeSquared2D() > FMath::Square(25.0f))
    {
        MoveHoriz = FVector(Velocity.X, Velocity.Y, 0.0f).GetSafeNormal();
    }
    else if (!Acceleration.IsNearlyZero())
    {
        MoveHoriz = FVector(Acceleration.X, Acceleration.Y, 0.0f).GetSafeNormal();
    }

    if (MoveHoriz.IsNearlyZero())
    {
        return 0.0f;
    }

    const FVector SlopeMoveDir = FVector::VectorPlaneProject(MoveHoriz, FloorNormal).GetSafeNormal();
    return SlopeMoveDir.IsNearlyZero() ? 0.0f : -SlopeMoveDir.Z;
}

bool UParkourMovementComponent::SweepSlideFloor(float ExtraDistance, FHitResult& OutHit, float& OutBottomGap) const
{
    OutHit.Reset();
    OutBottomGap = 0.0f;

    if (CharacterOwner == nullptr || UpdatedComponent == nullptr || GetWorld() == nullptr)
    {
        return false;
    }

    const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
    if (Capsule == nullptr)
    {
        return false;
    }

    const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const float Radius = Capsule->GetScaledCapsuleRadius();
    const float SphereRadius = FMath::Max(10.0f, Radius * 0.75f);
    const float BaseBottomDist = FMath::Max(0.0f, HalfHeight - SphereRadius);

    const FVector Start = UpdatedComponent->GetComponentLocation();
    const FVector End = Start - FVector::UpVector * (BaseBottomDist + ExtraDistance);
    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ParkourSlideFloorSweep), false, CharacterOwner);

    if (GetWorld()->SweepSingleByChannel(
            OutHit,
            Start,
            End,
            FQuat::Identity,
            ECC_Visibility,
            FCollisionShape::MakeSphere(SphereRadius),
            QueryParams) &&
        !OutHit.bStartPenetrating &&
        OutHit.bBlockingHit)
    {
        OutBottomGap = OutHit.Distance - BaseBottomDist;
        return true;
    }

    const FVector LineEnd = Start - FVector::UpVector * (HalfHeight + ExtraDistance);
    if (GetWorld()->LineTraceSingleByChannel(OutHit, Start, LineEnd, ECC_Visibility, QueryParams) && OutHit.bBlockingHit)
    {
        OutBottomGap = OutHit.Distance - HalfHeight;
        return true;
    }

    return false;
}

float UParkourMovementComponent::GetBaseGroundMaxSpeed() const
{
    const FParkourTuning& Tuning = GetTuning();
    const UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this);
    const float CloudSpeedMult = Cloud != nullptr ? Cloud->GetLiveTuning().SpeedMultiplier : 1.0f;
    if (IsCrouching() || bWantsToCrouch)
    {
        return Tuning.MaxCrouchSpeed * CloudSpeedMult;
    }
    if (IsSprinting())
    {
        return Tuning.SprintSpeed * CloudSpeedMult;
    }
    return Tuning.MaxWalkSpeed * CloudSpeedMult;
}

float UParkourMovementComponent::GetMaxSpeed() const
{
    const FParkourTuning& Tuning = GetTuning();
    const UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this);
    const float CloudSpeedMult = Cloud != nullptr ? Cloud->GetLiveTuning().SpeedMultiplier : 1.0f;
    if (IsGrappling())
    {
        return Tuning.GrappleMaxSpeed * CloudSpeedMult;
    }
    if (IsSliding() || IsWallRunning())
    {
        const float ModeSpeed = (IsWallRunning() ? Tuning.WallRunSpeed : Tuning.MaxWalkSpeed) * CloudSpeedMult;
        return FMath::Max(ModeSpeed, Velocity.Size2D());
    }
    if (IsFalling())
    {
        if (IsCrouching() || bWantsToCrouch)
        {
            // Preserve existing airborne momentum while crouched in air so jump->crouch->air-jump carries into a slide,
            // without allowing acceleration up to sprint speed from crouch.
            return FMath::Max(Tuning.MaxCrouchSpeed * CloudSpeedMult, Velocity.Size2D());
        }
        return IsSprinting()
            ? FMath::Max(Tuning.SprintSpeed * CloudSpeedMult, IsRecoilFrictionBypassed() ? Velocity.Size2D() : 0.0f)
            : FMath::Max(Tuning.MaxWalkSpeed * CloudSpeedMult, IsRecoilFrictionBypassed() ? Velocity.Size2D() : 0.0f);
    }

    const float BaseFlatSpeed = GetBaseGroundMaxSpeed();
    float TargetSpeed = BaseFlatSpeed;

    if (Tuning.bEnableSlopePhysics && IsMovingOnGround())
    {
        FVector FloorNormal = FVector::UpVector;
        float SlopeSin = 0.0f;
        FVector DownhillDir3D = FVector::ZeroVector;
        if (GetGroundSlopeInfo(FloorNormal, SlopeSin, DownhillDir3D))
        {
            const float SignedSlopeGrade = ComputeSignedSlopeGrade(FloorNormal);
            if (SignedSlopeGrade > 0.0f)
            {
                TargetSpeed = FMath::Min(
                    Tuning.MaxSlopeSpeed,
                    BaseFlatSpeed * (1.0f + SignedSlopeGrade * Tuning.WalkSlopeDownhillSpeedBonusScale));
            }
            else if (SignedSlopeGrade < 0.0f)
            {
                const float UphillGrade = -SignedSlopeGrade;
                const float UphillMultiplier = FMath::Max(
                    Tuning.MinUphillSpeedMultiplier,
                    1.0f - UphillGrade * Tuning.WalkSlopeUphillSpeedPenaltyScale);
                TargetSpeed = BaseFlatSpeed * UphillMultiplier;
            }
        }
    }

    return FMath::Max(TargetSpeed, IsRecoilFrictionBypassed() ? Velocity.Size2D() : 0.0f);
}

float UParkourMovementComponent::GetMaxBrakingDeceleration() const
{
    if (IsSliding())
    {
        return IsRecoilFrictionBypassed() ? 0.0f : GetTuning().SlideBrakingDeceleration;
    }
    if ((IsFalling() && (IsCrouching() || bWantsToCrouch)) || IsRecoilFrictionBypassed())
    {
        return 0.0f;
    }
    return Super::GetMaxBrakingDeceleration();
}

bool UParkourMovementComponent::CanCrouchInCurrentState() const
{
    if (!CanEverCrouch())
    {
        return false;
    }

    return (IsFalling() || IsMovingOnGround() || IsSliding())
        && UpdatedComponent != nullptr
        && !UpdatedComponent->IsSimulatingPhysics();
}

void UParkourMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
    if (IsRecoilFrictionBypassed() && IsMovingOnGround() && !IsSliding())
    {
        Super::CalcVelocity(DeltaTime, FMath::Min(Friction, 0.1f), bFluid, 0.0f);
        return;
    }

    const FParkourTuning& Tuning = GetTuning();
    if (!Tuning.bEnableSlopePhysics || !IsMovingOnGround() || IsSliding())
    {
        Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
        return;
    }

    FVector FloorNormal = FVector::UpVector;
    float SlopeSin = 0.0f;
    FVector DownhillDir3D = FVector::ZeroVector;
    const bool bHasSlope = GetGroundSlopeInfo(FloorNormal, SlopeSin, DownhillDir3D);

    const float BaseFlatSpeed = GetBaseGroundMaxSpeed();
    const FVector PreVelocity = Velocity;
    const float PreSpeed2D = PreVelocity.Size2D();
    const bool bZeroAccel = Acceleration.IsZero();
    const FVector AccelDir2D = bZeroAccel ? FVector::ZeroVector : Acceleration.GetSafeNormal2D();
    const float SignedSlopeGrade = bHasSlope ? ComputeSignedSlopeGrade(FloorNormal) : 0.0f;
    const float EffectiveSlopeMaxSpeed = GetMaxSpeed();

    // Smoothly bleed downhill overspeed onto flat ground or apply uphill drag instead of UE's harsh high-friction snap.
    if (!bZeroAccel && PreSpeed2D > EffectiveSlopeMaxSpeed + KINDA_SMALL_NUMBER && PreSpeed2D > KINDA_SMALL_NUMBER)
    {
        const FVector VelDir2D = PreVelocity.GetSafeNormal2D();
        if (FVector::DotProduct(VelDir2D, AccelDir2D) > 0.0f)
        {
            FVector SteeredDir2D = (VelDir2D + (AccelDir2D - VelDir2D) * FMath::Min(DeltaTime * FMath::Max(1.0f, Friction), 1.0f)).GetSafeNormal();
            if (SteeredDir2D.IsNearlyZero())
            {
                SteeredDir2D = VelDir2D;
            }

            float BleedDecel = Tuning.SlopeOverspeedBleedDeceleration;
            if (SignedSlopeGrade < 0.0f)
            {
                BleedDecel += FMath::Abs(GetGravityZ()) * (-SignedSlopeGrade) * Tuning.WalkSlopeUphillDecelMultiplier;
            }
            const float NewSpeed2D = FMath::Max(EffectiveSlopeMaxSpeed, PreSpeed2D - BleedDecel * DeltaTime);
            Velocity.X = SteeredDir2D.X * NewSpeed2D;
            Velocity.Y = SteeredDir2D.Y * NewSpeed2D;
            return;
        }
    }

    const FVector SavedAcceleration = Acceleration;
    if (!bZeroAccel && SignedSlopeGrade < 0.0f)
    {
        const float UphillGrade = -SignedSlopeGrade;
        const float UphillAccelScale = FMath::Max(0.45f, 1.0f - UphillGrade * 0.55f);
        Acceleration *= UphillAccelScale;
    }

    Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
    Acceleration = SavedAcceleration;

    if (bHasSlope && SignedSlopeGrade > 0.0f && !bZeroAccel)
    {
        const FVector DownhillHorizDir = FVector(DownhillDir3D.X, DownhillDir3D.Y, 0.0f).GetSafeNormal();
        if (FVector::DotProduct(AccelDir2D, DownhillHorizDir) > 0.1f)
        {
            // Prevent player input MaxAcceleration from snapping speed past BaseFlatSpeed instantly;
            // let gravity along the slope accelerate speed smoothly up toward EffectiveSlopeMaxSpeed.
            const float NonSlopeCap = FMath::Max(PreSpeed2D, BaseFlatSpeed);
            const float PostSuperSpeed2D = Velocity.Size2D();
            if (PostSuperSpeed2D > NonSlopeCap)
            {
                const float Scale = NonSlopeCap / PostSuperSpeed2D;
                Velocity.X *= Scale;
                Velocity.Y *= Scale;
            }

            const float DownhillAccel = FMath::Abs(GetGravityZ()) * SignedSlopeGrade * Tuning.WalkSlopeDownhillAccelMultiplier;
            const FVector CurrentHorizDir = !Velocity.IsNearlyZero(1.0f) ? Velocity.GetSafeNormal2D() : AccelDir2D;
            const float CurrentSpeed2D = Velocity.Size2D();
            const float BoostedSpeed2D = FMath::Min(EffectiveSlopeMaxSpeed, CurrentSpeed2D + DownhillAccel * DeltaTime);
            Velocity.X = CurrentHorizDir.X * BoostedSpeed2D;
            Velocity.Y = CurrentHorizDir.Y * BoostedSpeed2D;
        }
    }
    else if (bHasSlope && SignedSlopeGrade < 0.0f && bZeroAccel && Velocity.SizeSquared2D() > KINDA_SMALL_NUMBER)
    {
        const float UphillDecel = FMath::Abs(GetGravityZ()) * (-SignedSlopeGrade) * Tuning.WalkSlopeUphillDecelMultiplier;
        const float CurrentSpeed2D = Velocity.Size2D();
        const float SlowedSpeed2D = FMath::Max(0.0f, CurrentSpeed2D - UphillDecel * DeltaTime);
        const float Scale = SlowedSpeed2D / CurrentSpeed2D;
        Velocity.X *= Scale;
        Velocity.Y *= Scale;
    }
}

bool UParkourMovementComponent::IsRecoilFrictionBypassed() const
{
    return GetWorld() != nullptr && GetWorld()->GetTimeSeconds() < RecoilFrictionBypassEndTime;
}

void UParkourMovementComponent::ApplyWeaponRecoilImpulse(
    const FVector& ImpulseDirection,
    float ImpulseMagnitude,
    float AirborneMultiplier,
    bool bCancelDownwardVelocityOnAirBoost,
    float GroundKnockbackMinUpwardZ,
    float GroundFrictionBypassTime,
    float GroundKnockbackThreshold)
{
    if (CharacterOwner == nullptr || UpdatedComponent == nullptr || GetWorld() == nullptr ||
        ImpulseMagnitude <= KINDA_SMALL_NUMBER || ImpulseDirection.IsNearlyZero())
    {
        return;
    }

    const FVector Dir = ImpulseDirection.GetSafeNormal();
    const bool bDetachingFromWallRun = IsWallRunning() && ImpulseMagnitude >= GroundKnockbackThreshold;
    const bool bDetachingFromWallClimb = IsWallClimbing() && ImpulseMagnitude >= GroundKnockbackThreshold;
    if (bDetachingFromWallRun)
    {
        DetachWallRun(false);
    }
    else if (bDetachingFromWallClimb)
    {
        DetachWallClimb(false);
    }

    const bool bAirborne = IsFalling() || IsGrappling() || bDetachingFromWallRun || bDetachingFromWallClimb;
    const bool bGroundedState = !bAirborne && (IsMovingOnGround() || IsSliding());
    const float EffectiveScale = bAirborne ? FMath::Max(0.1f, AirborneMultiplier) : 1.0f;
    FVector Boost = Dir * (ImpulseMagnitude * EffectiveScale);

    if (bAirborne && bCancelDownwardVelocityOnAirBoost && Boost.Z > 40.0f && Velocity.Z < 0.0f)
    {
        Velocity.Z = 0.0f;
    }

    if (bGroundedState)
    {
        if (ImpulseMagnitude >= GroundKnockbackThreshold)
        {
            if (GroundFrictionBypassTime > 0.0f)
            {
                RecoilFrictionBypassEndTime = GetWorld()->GetTimeSeconds() + GroundFrictionBypassTime;
            }
            if (Boost.Z < GroundKnockbackMinUpwardZ)
            {
                Boost.Z = GroundKnockbackMinUpwardZ;
            }
            if (Boost.Z >= 120.0f)
            {
                SetMovementMode(MOVE_Falling);
            }
        }
        else if (Boost.Z < 0.0f)
        {
            Boost.Z = 0.0f;
        }
    }

    constexpr float MaxCombinedBoostSpeed = 3500.0f;
    Velocity = (Velocity + Boost).GetClampedToMaxSize(MaxCombinedBoostSpeed);
}

void UParkourMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
    if (CharacterOwner == nullptr || UpdatedComponent == nullptr)
    {
        return;
    }

    const FParkourTuning& Tuning = GetTuning();
    if (!FMath::IsNearlyEqual(GetCrouchedHalfHeight(), Tuning.SlideCapsuleHalfHeight))
    {
        SetCrouchedHalfHeight(Tuning.SlideCapsuleHalfHeight);
    }

    Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

    const UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this);
    const float CloudGravityMult = Cloud != nullptr ? Cloud->GetLiveTuning().GravityMultiplier : 1.0f;
    const float DesiredGravity = FMath::Clamp(Tuning.Gravity * CloudGravityMult, 0.25f, 5.0f);
    if (!FMath::IsNearlyEqual(GravityScale, DesiredGravity))
    {
        GravityScale = DesiredGravity;
    }
    const float DesiredFirstJumpZ = ComputeJumpZForHeight(Tuning.FirstJumpHeight);
    if (!FMath::IsNearlyEqual(JumpZVelocity, DesiredFirstJumpZ))
    {
        JumpZVelocity = DesiredFirstJumpZ;
    }

    if (PostGrappleGraceTimer > 0.0f)
    {
        PostGrappleGraceTimer = FMath::Max(0.0f, PostGrappleGraceTimer - DeltaSeconds);
        if (PostGrappleGraceTimer <= 0.0f)
        {
            RecentGrappleTargetActor.Reset();
        }
    }

    if (bGrappleExtending)
    {
        if (!UpdateDynamicGrappleTarget())
        {
            return;
        }
        GrappleExtendElapsed += DeltaSeconds;
        if (GrappleExtendElapsed >= GrappleExtendDuration)
        {
            CompleteGrappleConnection();
        }
    }

    if (IsMovingOnGround())
    {
        if (bSlideInputHeld)
        {
            CharacterOwner->Crouch();
            TryStartSlide();
        }
        if (!IsSliding() && IsCrouching())
        {
            TryStartSlopeSlide();
        }
    }
    else if (IsFalling())
    {
        TryStartWallClimb();
       if (IsFalling())
        {
            TickWallRunTrace(DeltaSeconds);
        }
    }

    if (bDebugEnabled)
    {
        DrawParkourDebug();
    }
}

void UParkourMovementComponent::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
    const bool bWasSliding = PreviousMovementMode == MOVE_Custom &&
        PreviousCustomMode == static_cast<uint8>(ECustomMovementMode::CMOVE_Slide);
    const bool bWasWallRunning = PreviousMovementMode == MOVE_Custom &&
        PreviousCustomMode == static_cast<uint8>(ECustomMovementMode::CMOVE_WallRun);
    const bool bWasGrappling = PreviousMovementMode == MOVE_Custom &&
        PreviousCustomMode == static_cast<uint8>(ECustomMovementMode::CMOVE_Grapple);

    Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);

    if (bWasSliding && !IsSliding())
    {
        if (!bSlideInputHeld && CharacterOwner != nullptr)
        {
            CharacterOwner->UnCrouch();
        }
        OnSlideEnded.Broadcast();
    }
    if (!bWasSliding && IsSliding())
    {
        const FVector Loc = UpdatedComponent != nullptr ? UpdatedComponent->GetComponentLocation() : FVector::ZeroVector;
        OnSlideStarted.Broadcast(Loc, Velocity.Size2D());
    }

    if (bWasWallRunning && !IsWallRunning())
    {
        OnWallRunEnded.Broadcast();
    }
    if (bWasGrappling && !IsGrappling())
    {
        GrappleTargetActor.Reset();
        GrappleTargetComponent.Reset();
        GrappleLocalOffset = FVector::ZeroVector;
        OnGrappleEnded.Broadcast();
    }

    if (IsWallRunning())
    {
        ResetAirJumps();
        WallRunElapsed = 0.0f;
        OnWallRunStarted.Broadcast(CurrentWallRunSide);
    }
    if (IsGrappling())
    {
        // Restore air jump on grapple attach so cancelling a grapple leaves the air jump available.
        ResetAirJumps();
    }

    if (IsFalling())
    {
        // Allow re-triggering a slide on touchdown if the player goes airborne and holds crouch into landing.
        bSlideConsumedForInput = false;
    }

    if (IsMovingOnGround())
    {
        ResetAirJumps();
        bClimbLockedUntilLanding = false;
        CurrentWallClimbDistance = 0.0f;
        CurrentWallClimbTime = 0.0f;

        if (PreviousMovementMode == MOVE_Falling && bSlideInputHeld)
        {
            if (CharacterOwner != nullptr)
            {
                CharacterOwner->Crouch();
            }
            TryStartSlide(true);
        }
    }
}

void UParkourMovementComponent::PhysCustom(float DeltaTime, int32 Iterations)
{
    if (DeltaTime < ParkourMinTickTime || CharacterOwner == nullptr || UpdatedComponent == nullptr)
    {
        return;
    }

    switch (GetParkourMode())
    {
    case ECustomMovementMode::CMOVE_Slide:
        PhysSlide(DeltaTime, Iterations);
        break;
    case ECustomMovementMode::CMOVE_WallRun:
        PhysWallRun(DeltaTime, Iterations);
        break;
    case ECustomMovementMode::CMOVE_WallClimb:
        PhysWallClimb(DeltaTime, Iterations);
        break;
    case ECustomMovementMode::CMOVE_Grapple:
        PhysGrapple(DeltaTime, Iterations);
        break;
    default:
        SetMovementMode(MOVE_Falling);
        break;
    }
}

void UParkourMovementComponent::SetSlideInput(bool bHeld)
{
    bSlideInputHeld = bHeld;
    if (bHeld)
    {
        if (CharacterOwner != nullptr)
        {
            CharacterOwner->Crouch();
        }
        TryStartSlide();
    }
    else
    {
        bSlideConsumedForInput = false;
        if (IsSliding())
        {
            TryEndSlide();
        }
        else if (CharacterOwner != nullptr)
        {
            CharacterOwner->UnCrouch();
        }
    }
}

void UParkourMovementComponent::TryStartSlide(bool bFromAirLanding)
{
    const bool bHasSlideTrigger = bSprintInputHeld || bFromAirLanding;
    if (!bHasSlideTrigger || !IsMovingOnGround() || IsSliding() || bSlideConsumedForInput || CharacterOwner == nullptr || GetWorld() == nullptr)
    {
        return;
    }

    const FParkourTuning& Tuning = GetTuning();
    const float Speed = Velocity.Size2D();
    const float Now = GetWorld()->GetTimeSeconds();
    const float SprintReferenceSpeed = FMath::Max(Tuning.MaxWalkSpeed, Tuning.SprintSpeed);
    const float MinSlideEntrySpeed = FMath::Max(1.0f, FMath::Min(Tuning.MinSlideEntrySpeed, SprintReferenceSpeed * 0.5f));
    if (Speed < MinSlideEntrySpeed)
    {
        return;
    }

    bSlideConsumedForInput = true;
    if (Now - LastSlideStartTime >= Tuning.SlideImpulseCooldown)
    {
        LastSlideStartTime = Now;
        const FVector SlideDirection = Velocity.GetSafeNormal2D();
        Velocity += SlideDirection * Tuning.SlideImpulse;
    }
    SetParkourMode(ECustomMovementMode::CMOVE_Slide);
}

void UParkourMovementComponent::TryStartSlopeSlide()
{
    const FParkourTuning& Tuning = GetTuning();
    if (!Tuning.bEnableSlopePhysics || !bSlideInputHeld || !IsMovingOnGround() || IsSliding() || !IsCrouching() || CharacterOwner == nullptr ||
        UpdatedComponent == nullptr || GetWorld() == nullptr)
    {
        return;
    }

    if (Velocity.Size() < Tuning.MinSlideExitSpeed)
    {
        return;
    }

    FHitResult FloorHit;
    float BottomGap = 0.0f;
    if (!SweepSlideFloor(18.0f, FloorHit, BottomGap) || !IsSlopeSurface(FloorHit.ImpactNormal))
    {
        return;
    }

    // Only auto-start a slope slide when moving downhill; crouching uphill stays in controlled crouch-walk.
    const FVector FloorNormal = FloorHit.ImpactNormal.GetSafeNormal();
    const FVector GravityOnSlope = FVector::VectorPlaneProject(FVector(0.0f, 0.0f, GetGravityZ()), FloorNormal);
    if (GravityOnSlope.IsNearlyZero() || FVector::DotProduct(Velocity, GravityOnSlope) <= 0.0f)
    {
        return;
    }

    SetParkourMode(ECustomMovementMode::CMOVE_Slide);
}

void UParkourMovementComponent::PhysSlide(float DeltaTime, int32 Iterations)
{
    if (CharacterOwner == nullptr || UpdatedComponent == nullptr)
    {
        return;
    }

    if (!bSlideInputHeld)
    {
        TryEndSlide();
        return;
    }

    const FParkourTuning& Tuning = GetTuning();

    FVector FloorNormal = FVector::UpVector;
    bool bHasWalkableFloor = false;
    bool bSlidingDownhill = false;
    bool bSlidingUphill = false;
    FVector GravityOnSlope = FVector::ZeroVector;

    FHitResult PreFloorHit;
    float PreBottomGap = 0.0f;
    if (SweepSlideFloor(20.0f, PreFloorHit, PreBottomGap) && PreFloorHit.ImpactNormal.Z >= GetWalkableFloorZ())
    {
        FloorNormal = PreFloorHit.ImpactNormal.GetSafeNormal();
        bHasWalkableFloor = true;

        if (Tuning.bEnableSlopePhysics && IsSlopeSurface(FloorNormal))
        {
            GravityOnSlope = FVector::VectorPlaneProject(FVector(0.0f, 0.0f, GetGravityZ()), FloorNormal);
            const float GravityDot = FVector::DotProduct(Velocity, GravityOnSlope);
            bSlidingDownhill = !GravityOnSlope.IsNearlyZero() && GravityDot > 0.0f;
            bSlidingUphill = !GravityOnSlope.IsNearlyZero() && GravityDot < 0.0f;
        }
    }

    // Apply momentum decay directly instead of CalcVelocity so holding movement keys cannot bypass braking.
    const bool bBypassBraking = IsRecoilFrictionBypassed();
    const float EffectiveFriction = bBypassBraking
        ? 0.02f
        : (bSlidingDownhill ? FMath::Min(Tuning.SlideFriction, 0.03f) : Tuning.SlideFriction);
    const float EffectiveBrakingDecel = (bSlidingDownhill || bBypassBraking) ? 0.0f : Tuning.SlideBrakingDeceleration;
    ApplyVelocityBraking(DeltaTime, EffectiveFriction, EffectiveBrakingDecel);

    if (bHasWalkableFloor)
    {
        const float PreSlopeSpeed = Velocity.Size();
        if (bSlidingDownhill)
        {
            const float SpeedCap = FMath::Max(PreSlopeSpeed, Tuning.MaxSlopeSpeed);
            Velocity += GravityOnSlope * Tuning.SlideSlopeDownhillAccelMultiplier * DeltaTime;
            if (Velocity.SizeSquared() > FMath::Square(SpeedCap))
            {
                Velocity = Velocity.GetSafeNormal() * SpeedCap;
            }
        }
        else if (bSlidingUphill)
        {
            const FVector PreGravityVel = Velocity;
            Velocity += GravityOnSlope * Tuning.SlideSlopeUphillDecelMultiplier * DeltaTime;
            if (FVector::DotProduct(Velocity, PreGravityVel) <= 0.0f)
            {
                Velocity = FVector::ZeroVector;
            }
        }
        else if (!GravityOnSlope.IsNearlyZero())
        {
            Velocity += GravityOnSlope * DeltaTime;
        }

        const float PreProjectSpeed = Velocity.Size();
        const FVector ProjectedVel = FVector::VectorPlaneProject(Velocity, FloorNormal);
        if (!ProjectedVel.IsNearlyZero())
        {
            // Preserve downhill slope speed across ramp angle seams instead of losing energy to plane projection.
            Velocity = bSlidingDownhill
                ? (ProjectedVel.GetSafeNormal() * PreProjectSpeed)
                : ProjectedVel;
        }
    }

    // Allow only limited lateral steering without adding forward/backward momentum.
    const float PreSteerSpeed = Velocity.Size();
    if (PreSteerSpeed > KINDA_SMALL_NUMBER && !Acceleration.IsNearlyZero() && Tuning.SlideControl > 0.0f)
    {
        FVector InputDirection = Acceleration.GetSafeNormal();
        if (bHasWalkableFloor)
        {
            InputDirection = FVector::VectorPlaneProject(InputDirection, FloorNormal).GetSafeNormal();
        }
        const FVector CurrentDirection = Velocity / PreSteerSpeed;
        const FVector LateralDirection = InputDirection - CurrentDirection * FVector::DotProduct(InputDirection, CurrentDirection);
        if (!LateralDirection.IsNearlyZero())
        {
            const float LateralAccel = GetMaxAcceleration() * Tuning.SlideControl;
            Velocity = (Velocity + LateralDirection * LateralAccel * DeltaTime).GetSafeNormal() * PreSteerSpeed;
        }
    }

    const FVector PreMoveLocation = UpdatedComponent->GetComponentLocation();
    const FVector SlideDelta = Velocity * DeltaTime;
    MoveSwept(SlideDelta, DeltaTime, Iterations);
    const FVector ActualMoved = UpdatedComponent->GetComponentLocation() - PreMoveLocation;
    if (SlideDelta.SizeSquared() > FMath::Square(0.5f) && ActualMoved.SizeSquared() < FMath::Square(0.05f * SlideDelta.Size()))
    {
        Velocity = FVector::ZeroVector;
    }

    FHitResult PostFloorHit;
    float PostBottomGap = 0.0f;
    if (!SweepSlideFloor(26.0f, PostFloorHit, PostBottomGap) || PostFloorHit.ImpactNormal.Z < GetWalkableFloorZ())
    {
        SetMovementMode(MOVE_Falling);
        return;
    }

    // Keep the capsule seated onto convex downward slopes so cresting into a downhill ramp keeps sliding smoothly.
    if (bHasWalkableFloor && PostBottomGap > 0.5f && PostBottomGap <= 22.0f && Velocity.Z <= 80.0f)
    {
        FHitResult StepDownHit;
        SafeMoveUpdatedComponent(
            FVector(0.0f, 0.0f, -(PostBottomGap - 0.1f)),
            UpdatedComponent->GetComponentQuat(),
            true,
            StepDownHit);
        bHasWalkableFloor = PostFloorHit.ImpactNormal.Z >= GetWalkableFloorZ();
    }

    const float SlideSpeed = bHasWalkableFloor ? Velocity.Size() : Velocity.Size2D();
    if (SlideSpeed < Tuning.MinSlideExitSpeed)
    {
        TryEndSlide();
    }
}

void UParkourMovementComponent::TryEndSlide()
{
    SetMovementMode(MOVE_Walking);
    if (!bSlideInputHeld && CharacterOwner != nullptr)
    {
        CharacterOwner->UnCrouch();
    }
}

bool UParkourMovementComponent::HandleJumpPressed()
{
    if (IsSliding())
    {
        Velocity.Z = ComputeJumpZForHeight(GetTuning().FirstJumpHeight);
        SetMovementMode(MOVE_Falling);
        if (UpdatedComponent != nullptr)
        {
            OnJumpExecuted.Broadcast(false, UpdatedComponent->GetComponentLocation());
        }
        return true;
    }
    if (IsWallRunning())
    {
        DetachWallRun(true);
        return true;
    }
    if (IsWallClimbing())
    {
        DetachWallClimb(true);
        return true;
    }
    if (IsGrappling())
    {
        ReleaseGrappleHook();
        return true;
    }
    if (IsFalling() && RemainingAirJumps > 0)
    {
        ExecuteDoubleJump();
        return true;
    }
    return false;
}

void UParkourMovementComponent::ExecuteDoubleJump()
{
    if (CharacterOwner == nullptr || RemainingAirJumps <= 0)
    {
        return;
    }

    const float CurrentHorizontalSpeed = Velocity.Size2D();
    FVector HorizontalDirection = Velocity.GetSafeNormal2D();
    const FVector InputDirection = CharacterOwner->GetPendingMovementInputVector().GetSafeNormal2D();
    if (!InputDirection.IsNearlyZero())
    {
        HorizontalDirection = (HorizontalDirection + InputDirection * 0.7f).GetSafeNormal2D();
    }
    if (!HorizontalDirection.IsNearlyZero())
    {
        const float PreservedSpeed = FMath::Max(CurrentHorizontalSpeed, GetTuning().MinSlideEntrySpeed * 0.5f);
        Velocity.X = HorizontalDirection.X * PreservedSpeed;
        Velocity.Y = HorizontalDirection.Y * PreservedSpeed;
    }
    Velocity.Z = ComputeJumpZForHeight(GetTuning().SecondJumpHeight);
    --RemainingAirJumps;
    SetMovementMode(MOVE_Falling);
    if (UpdatedComponent != nullptr)
    {
        OnJumpExecuted.Broadcast(true, UpdatedComponent->GetComponentLocation());
    }
}

float UParkourMovementComponent::ComputeJumpZForHeight(float TargetHeightCm) const
{
    const float RawGravity = (GetWorld() != nullptr) ? FMath::Abs(GetGravityZ()) : (980.0f * FMath::Max(0.1f, GravityScale));
    const float GravityMag = FMath::Max(1.0f, RawGravity);
    return FMath::Sqrt(2.0f * GravityMag * FMath::Max(1.0f, TargetHeightCm));
}

void UParkourMovementComponent::TickWallRunTrace(float DeltaTime)
{
    if (!IsFalling() || IsGrappling() || IsWallClimbing() || GetCurrentSpeed2D() < GetTuning().MinWallRunSpeed)
    {
        return;
    }

    FHitResult Hit;
    if (TraceForRunnableWall(EWallRunSide::Left, Hit) || TraceForRunnableWall(EWallRunSide::Right, Hit))
    {
        EngageWallRun(Hit);
    }
}

bool UParkourMovementComponent::TraceForRunnableWall(EWallRunSide Side, FHitResult& OutHit) const
{
    if (CharacterOwner == nullptr || UpdatedComponent == nullptr || GetWorld() == nullptr)
    {
        return false;
    }

    const FVector Right = CharacterOwner->GetActorRightVector();
    const FVector SideDirection = Side == EWallRunSide::Right ? Right : -Right;
    const FVector Start = UpdatedComponent->GetComponentLocation();
    const FVector End = Start + SideDirection * GetTuning().WallRunTraceDistance;
    LastWallTraceStart = Start;
    LastWallTraceEnd = End;
    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ParkourWallRunTrace), false, CharacterOwner);
    const bool bHit = GetWorld()->LineTraceSingleByChannel(OutHit, Start, End, ECC_Visibility, QueryParams);
    return bHit && FMath::Abs(OutHit.ImpactNormal.Z) <= GetTuning().MaxRunnableWallNormalZ;
}

void UParkourMovementComponent::EngageWallRun(const FHitResult& Hit)
{
    if (GetWorld() == nullptr || Hit.GetComponent() == nullptr || GetCurrentSpeed2D() < GetTuning().MinWallRunSpeed)
    {
        return;
    }

    const float Now = GetWorld()->GetTimeSeconds();
    if (LastDetachedWallComponent.IsValid() && LastDetachedWallComponent.Get() == Hit.GetComponent() &&
        Now - LastWallDetachTime < GetTuning().WallRunReattachCooldown)
    {
        return;
    }

    WallNormal = Hit.ImpactNormal.GetSafeNormal();
    WallRunDirection = FVector::CrossProduct(WallNormal, FVector::UpVector).GetSafeNormal();
    if (FVector::DotProduct(WallRunDirection, Velocity) < 0.0f)
    {
        WallRunDirection *= -1.0f;
    }
    if (WallRunDirection.IsNearlyZero())
    {
        return;
    }

    CurrentWallComponent = Hit.GetComponent();
    CurrentWallRunSide = FVector::DotProduct(WallNormal, CharacterOwner->GetActorRightVector()) < 0.0f
        ? EWallRunSide::Right
        : EWallRunSide::Left;
    ResetAirJumps();
    SetParkourMode(ECustomMovementMode::CMOVE_WallRun);
}

void UParkourMovementComponent::PhysWallRun(float DeltaTime, int32 Iterations)
{
    if (CharacterOwner == nullptr || UpdatedComponent == nullptr)
    {
        return;
    }

    FHitResult WallHit;
    if (!TraceForRunnableWall(CurrentWallRunSide, WallHit) || GetCurrentSpeed2D() < GetTuning().MinWallRunSpeed)
    {
        DetachWallRun(false);
        return;
    }

    WallNormal = WallHit.ImpactNormal.GetSafeNormal();
    CurrentWallComponent = WallHit.GetComponent();
    const FVector Input = CharacterOwner->GetLastMovementInputVector().GetSafeNormal2D();
    if (!Input.IsNearlyZero() && FVector::DotProduct(Input, WallRunDirection) < -0.65f)
    {
        DetachWallRun(false);
        return;
    }

    WallRunElapsed += DeltaTime;
    if (WallRunElapsed >= GetTuning().MaxWallRunDuration)
    {
        DetachWallRun(false);
        return;
    }

    const UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this);
    const float CloudSpeedMult = Cloud != nullptr ? Cloud->GetLiveTuning().SpeedMultiplier : 1.0f;
    const float HorizontalSpeed = FMath::Max(Velocity.Size2D(), GetTuning().WallRunSpeed * CloudSpeedMult);
    Velocity.X = WallRunDirection.X * HorizontalSpeed;
    Velocity.Y = WallRunDirection.Y * HorizontalSpeed;
    Velocity.Z += GetGravityZ() * GetTuning().WallRunGravityScale * DeltaTime;
    Velocity += -WallNormal * GetTuning().WallRunStickForce * DeltaTime;
    MoveSwept(Velocity * DeltaTime, DeltaTime, Iterations);
}

void UParkourMovementComponent::DetachWallRun(bool bWallJump)
{
    if (!IsWallRunning())
    {
        return;
    }

    if (GetWorld() != nullptr)
    {
        LastWallDetachTime = GetWorld()->GetTimeSeconds();
    }
    LastDetachedWallComponent = CurrentWallComponent;
    if (bWallJump)
    {
        Velocity += WallNormal * GetTuning().WallJumpOutwardForce + FVector::UpVector * GetTuning().WallJumpUpwardForce;
        ResetAirJumps();
    }
    SetMovementMode(MOVE_Falling);
    if (bWallJump && UpdatedComponent != nullptr)
    {
        OnJumpExecuted.Broadcast(false, UpdatedComponent->GetComponentLocation());
    }
}

void UParkourMovementComponent::TryStartWallClimb()
{
    if (bClimbLockedUntilLanding || !IsFalling() || CharacterOwner == nullptr || UpdatedComponent == nullptr || GetWorld() == nullptr ||
        CharacterOwner->GetCapsuleComponent() == nullptr)
    {
        return;
    }

    const FVector Input = CharacterOwner->GetLastMovementInputVector().GetSafeNormal2D();
    const FVector Forward = CharacterOwner->GetActorForwardVector().GetSafeNormal2D();
    if (Forward.IsNearlyZero() || FVector::DotProduct(Input, Forward) < 0.2f)
    {
        return;
    }

    const FVector Origin = UpdatedComponent->GetComponentLocation();
    const float HalfHeight = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float TraceDist = GetTuning().WallClimbTraceDistance;
    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ParkourWallClimbTrace), false, CharacterOwner);

    FHitResult Hit;
    bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Origin, Origin + Forward * TraceDist, ECC_Visibility, QueryParams);
    if (!bHit)
    {
        // Also probe lower body so jumping near the top edge of a wall still catches for climb/mantle.
        const FVector LowerOrigin = Origin - FVector::UpVector * (HalfHeight * 0.45f);
        bHit = GetWorld()->LineTraceSingleByChannel(Hit, LowerOrigin, LowerOrigin + Forward * TraceDist, ECC_Visibility, QueryParams);
    }
    if (!bHit)
    {
        return;
    }

    const float FacingDot = FVector::DotProduct(Forward, -Hit.ImpactNormal.GetSafeNormal2D());
    const float MinimumFacingDot = FMath::Cos(FMath::DegreesToRadians(GetTuning().WallClimbFacingAngle));
    if (FMath::Abs(Hit.ImpactNormal.Z) > GetTuning().MaxRunnableWallNormalZ || FacingDot < MinimumFacingDot)
    {
        return;
    }

    WallNormal = Hit.ImpactNormal.GetSafeNormal2D();
    CurrentWallComponent = Hit.GetComponent();
    CurrentWallClimbDistance = 0.0f;
    CurrentWallClimbTime = 0.0f;
    bIsWallMantling = false;
    WallMantleElapsed = 0.0f;
    Velocity = FVector(Velocity.X * 0.25f, Velocity.Y * 0.25f, GetTuning().WallClimbSpeed);
    SetParkourMode(ECustomMovementMode::CMOVE_WallClimb);
}

void UParkourMovementComponent::PhysWallClimb(float DeltaTime, int32 Iterations)
{
    if (CharacterOwner == nullptr || UpdatedComponent == nullptr)
    {
        return;
    }

    if (bIsWallMantling)
    {
        PhysWallMantle(DeltaTime);
        return;
    }

    if (TryLedgeVault(false))
    {
        return;
    }

    CurrentWallClimbTime += DeltaTime;
    const FParkourTuning& Tuning = GetTuning();
    if (CurrentWallClimbDistance >= Tuning.MaxWallClimbHeight || CurrentWallClimbTime >= Tuning.MaxWallClimbDuration)
    {
        // Before giving up at the climb limit, check with full head-height reach so the player vaults instead of falling.
        if (TryLedgeVault(true))
        {
            return;
        }
        DetachWallClimb(false);
        return;
    }

    Velocity = FVector(0.0f, 0.0f, Tuning.WallClimbSpeed);
    const FVector Before = UpdatedComponent->GetComponentLocation();
    MoveSwept(Velocity * DeltaTime, DeltaTime, Iterations);
    CurrentWallClimbDistance += FMath::Max(0.0f, UpdatedComponent->GetComponentLocation().Z - Before.Z);

    if (UpdatedComponent->GetComponentLocation().Z - Before.Z < DeltaTime * Tuning.WallClimbSpeed * 0.25f)
    {
        if (TryLedgeVault(true))
        {
            return;
        }
        DetachWallClimb(false);
    }
}

bool UParkourMovementComponent::TryLedgeVault(bool bAllowHighReach)
{
    if (CharacterOwner == nullptr || UpdatedComponent == nullptr || GetWorld() == nullptr || CharacterOwner->GetCapsuleComponent() == nullptr)
    {
        return false;
    }

    const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
    const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const float CapsuleRadius = Capsule->GetScaledCapsuleRadius();
    const FVector Origin = UpdatedComponent->GetComponentLocation();

    FVector IntoWallDir = (-WallNormal).GetSafeNormal2D();
    if (IntoWallDir.IsNearlyZero())
    {
        IntoWallDir = CharacterOwner->GetActorForwardVector().GetSafeNormal2D();
    }
    if (IntoWallDir.IsNearlyZero())
    {
        return false;
    }

    const float ProbeDist = FMath::Max(GetTuning().WallClimbTraceDistance, CapsuleRadius + 60.0f);
    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ParkourLedgeTrace), false, CharacterOwner);

    const float TopProbeZ = bAllowHighReach ? (HalfHeight + 24.0f) : (HalfHeight * 0.65f);
    FHitResult UpperHit;
    const bool bUpperBlocked = GetWorld()->LineTraceSingleByChannel(
        UpperHit,
        Origin + FVector::UpVector * TopProbeZ,
        Origin + FVector::UpVector * TopProbeZ + IntoWallDir * ProbeDist,
        ECC_Visibility,
        QueryParams);
    if (bUpperBlocked)
    {
        return false;
    }

    // Check chest, waist, and shins so reaching an edge never misses between a single ray gap.
    FHitResult WallFaceHit;
    const float LowerHeights[3] = { HalfHeight * 0.25f, -HalfHeight * 0.25f, -HalfHeight * 0.78f };
    bool bFoundWallFace = false;
    for (float LocalZ : LowerHeights)
    {
        const FVector ProbeStart = Origin + FVector::UpVector * LocalZ;
        if (GetWorld()->LineTraceSingleByChannel(WallFaceHit, ProbeStart, ProbeStart + IntoWallDir * ProbeDist, ECC_Visibility, QueryParams) &&
            WallFaceHit.bBlockingHit)
        {
            bFoundWallFace = true;
            break;
        }
    }
    if (!bFoundWallFace)
    {
        return false;
    }

    const FVector StepOverXY = FVector(WallFaceHit.ImpactPoint.X, WallFaceHit.ImpactPoint.Y, 0.0f) + IntoWallDir * (CapsuleRadius + 14.0f);
    const FVector LipProbeXY = FVector(WallFaceHit.ImpactPoint.X, WallFaceHit.ImpactPoint.Y, 0.0f) + IntoWallDir * 12.0f;
    const float TopTraceZ = Origin.Z + HalfHeight + (bAllowHighReach ? 48.0f : 32.0f);
    const float BottomTraceZ = Origin.Z - HalfHeight - 16.0f;

    FHitResult LedgeTopHit;
    bool bFoundLedgeTop = GetWorld()->LineTraceSingleByChannel(
        LedgeTopHit,
        FVector(StepOverXY.X, StepOverXY.Y, TopTraceZ),
        FVector(StepOverXY.X, StepOverXY.Y, BottomTraceZ),
        ECC_Visibility,
        QueryParams) && LedgeTopHit.bBlockingHit && LedgeTopHit.ImpactNormal.Z >= GetWalkableFloorZ();

    if (!bFoundLedgeTop)
    {
        // Support thinner walls/parapets whose top surface stops closer than CapsuleRadius + 14 cm.
        bFoundLedgeTop = GetWorld()->LineTraceSingleByChannel(
            LedgeTopHit,
            FVector(LipProbeXY.X, LipProbeXY.Y, TopTraceZ),
            FVector(LipProbeXY.X, LipProbeXY.Y, BottomTraceZ),
            ECC_Visibility,
            QueryParams) && LedgeTopHit.bBlockingHit && LedgeTopHit.ImpactNormal.Z >= GetWalkableFloorZ();
    }

    if (!bFoundLedgeTop)
    {
        return false;
    }

    const FVector TargetLocation(StepOverXY.X, StepOverXY.Y, LedgeTopHit.ImpactPoint.Z + HalfHeight + 4.0f);
    const FCollisionShape StandCheckShape = FCollisionShape::MakeCapsule(CapsuleRadius * 0.88f, HalfHeight * 0.88f);
    if (GetWorld()->OverlapBlockingTestByChannel(TargetLocation, FQuat::Identity, ECC_Pawn, StandCheckShape, QueryParams))
    {
        return false;
    }

    const float RequiredLift = FMath::Max(0.0f, TargetLocation.Z - Origin.Z);
    bIsWallMantling = true;
    WallMantleElapsed = 0.0f;
    WallMantleDuration = FMath::Clamp(RequiredLift / 680.0f, 0.13f, 0.22f);
    WallMantleStartLocation = Origin;
    WallMantleTargetLocation = TargetLocation;
    WallMantleExitDirection = IntoWallDir;
    Velocity = FVector::ZeroVector;
    OnLedgeMantled.Broadcast(LedgeTopHit.ImpactPoint);
    return true;
}

void UParkourMovementComponent::PhysWallMantle(float DeltaTime)
{
    if (CharacterOwner == nullptr || UpdatedComponent == nullptr)
    {
        bIsWallMantling = false;
        return;
    }

    WallMantleElapsed += DeltaTime;
    const float Alpha = FMath::Clamp(WallMantleElapsed / FMath::Max(0.01f, WallMantleDuration), 0.0f, 1.0f);
    // Lift upward faster than pushing forward so the capsule bottom always clears the ledge corner without snagging.
    const float ZAlpha = 1.0f - FMath::Pow(1.0f - Alpha, 2.4f);
    const float XYAlpha = FMath::Pow(Alpha, 1.65f);

    FVector DesiredLocation;
    DesiredLocation.X = FMath::Lerp(WallMantleStartLocation.X, WallMantleTargetLocation.X, XYAlpha);
    DesiredLocation.Y = FMath::Lerp(WallMantleStartLocation.Y, WallMantleTargetLocation.Y, XYAlpha);
    DesiredLocation.Z = FMath::Lerp(WallMantleStartLocation.Z, WallMantleTargetLocation.Z, ZAlpha);

    const FVector Delta = DesiredLocation - UpdatedComponent->GetComponentLocation();
    if (!Delta.IsNearlyZero())
    {
        FHitResult Hit;
        SafeMoveUpdatedComponent(Delta, UpdatedComponent->GetComponentQuat(), true, Hit);
        if (Hit.IsValidBlockingHit())
        {
            SlideAlongSurface(Delta, 1.0f - Hit.Time, Hit.Normal, Hit, true);
        }
    }

    if (Alpha >= 1.0f)
    {
        const FParkourTuning& Tuning = GetTuning();
        bIsWallMantling = false;
        WallMantleElapsed = 0.0f;
        bClimbLockedUntilLanding = false;
        ResetAirJumps();
        const float ExitSpeed = FMath::Max(Tuning.LedgeVaultForwardForce, Tuning.MaxWalkSpeed * 0.60f);
        Velocity = WallMantleExitDirection * ExitSpeed;
        SetMovementMode(MOVE_Walking);
    }
}

void UParkourMovementComponent::DetachWallClimb(bool bWallJump)
{
    if (!IsWallClimbing())
    {
        return;
    }

    bIsWallMantling = false;
    WallMantleElapsed = 0.0f;
    bClimbLockedUntilLanding = !bWallJump;
    if (bWallJump)
    {
        Velocity = WallNormal * GetTuning().WallJumpOutwardForce + FVector::UpVector * GetTuning().WallJumpUpwardForce;
        ResetAirJumps();
    }
    SetMovementMode(MOVE_Falling);
    if (bWallJump && UpdatedComponent != nullptr)
    {
        OnJumpExecuted.Broadcast(false, UpdatedComponent->GetComponentLocation());
    }
}

bool UParkourMovementComponent::TraceGrappleTarget(FHitResult& OutHit, FVector& OutStart, FVector& OutEnd) const
{
    if (CharacterOwner == nullptr || GetWorld() == nullptr)
    {
        return false;
    }

    FVector ViewLocation = CharacterOwner->GetActorLocation();
    FRotator ViewRotation = CharacterOwner->GetActorRotation();
    if (const APlayerController* PlayerController = Cast<APlayerController>(CharacterOwner->GetController()))
    {
        PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
    }
    else
    {
        CharacterOwner->GetActorEyesViewPoint(ViewLocation, ViewRotation);
    }

    OutStart = ViewLocation;
    OutEnd = ViewLocation + ViewRotation.Vector() * GetTuning().MaxGrappleRange;
    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ParkourGrappleTrace), false, CharacterOwner);
    return GetWorld()->SweepSingleByChannel(
        OutHit, OutStart, OutEnd, FQuat::Identity,
        GetTuning().GrappleTraceChannel, FCollisionShape::MakeSphere(12.0f), QueryParams);
}

bool UParkourMovementComponent::CanGrappleCurrentAim() const
{
    FHitResult Hit;
    FVector TraceStart;
    FVector TraceEnd;
    return TraceGrappleTarget(Hit, TraceStart, TraceEnd) && IsValidGrappleHit(Hit);
}

bool UParkourMovementComponent::GetAimedGrapplePreviewTarget(FVector& OutWorldTarget, float& OutDistanceCm) const
{
    OutWorldTarget = FVector::ZeroVector;
    OutDistanceCm = 0.0f;

    FHitResult Hit;
    FVector TraceStart;
    FVector TraceEnd;
    if (!TraceGrappleTarget(Hit, TraceStart, TraceEnd) || !IsValidGrappleHit(Hit))
    {
        return false;
    }

    FVector TargetLoc = Hit.ImpactPoint;
    if (const AActor* HitActor = Hit.GetActor())
    {
        if (const UCombatTargetComponent* CombatTarget = HitActor->FindComponentByClass<UCombatTargetComponent>())
        {
            if (CombatTarget->GrappleAttachComponent != nullptr || CombatTarget->GrappleSocketName != NAME_None)
            {
                TargetLoc = CombatTarget->GetGrappleAttachWorldLocation(Hit.ImpactPoint);
            }
        }
    }

    OutWorldTarget = TargetLoc;
    OutDistanceCm = FVector::Distance(TraceStart, TargetLoc);
    return true;
}

float UParkourMovementComponent::GetGrappleExtendAlpha() const
{
    if (!bGrappleExtending)
    {
        return IsGrappling() ? 1.0f : 0.0f;
    }
    return FMath::Clamp(GrappleExtendElapsed / FMath::Max(0.001f, GrappleExtendDuration), 0.0f, 1.0f);
}

float UParkourMovementComponent::GetTimeSinceGrappleConnected() const
{
    if (!IsGrappling() || GetWorld() == nullptr)
    {
        return 0.0f;
    }
    return FMath::Max(0.0f, GetWorld()->GetTimeSeconds() - GrappleConnectedTime);
}

bool UParkourMovementComponent::IsCrouchOrSlideHeld() const
{
    return bSlideInputHeld || IsCrouching() || bWantsToCrouch;
}

AActor* UParkourMovementComponent::GetActiveOrRecentGrappleTargetActor() const
{
    if (GrappleTargetActor.IsValid())
    {
        return GrappleTargetActor.Get();
    }
    if (PostGrappleGraceTimer > 0.0f && RecentGrappleTargetActor.IsValid())
    {
        return RecentGrappleTargetActor.Get();
    }
    return nullptr;
}

void UParkourMovementComponent::LaunchFromMeleeBounce(float UpwardBoost, float ForwardBoost)
{
    if (CharacterOwner == nullptr || UpdatedComponent == nullptr)
    {
        return;
    }

    const bool bWasWallRunning = IsWallRunning();
    if (bWasWallRunning)
    {
        if (GetWorld() != nullptr)
        {
            LastWallDetachTime = GetWorld()->GetTimeSeconds();
        }
        LastDetachedWallComponent = CurrentWallComponent;
    }

    bGrappleExtending = false;
    GrappleExtendElapsed = 0.0f;
    GrappleTargetActor.Reset();
    GrappleTargetComponent.Reset();
    GrappleLocalOffset = FVector::ZeroVector;
    RecentGrappleTargetActor.Reset();
    PostGrappleGraceTimer = 0.0f;

    bIsWallMantling = false;
    WallMantleElapsed = 0.0f;
    bClimbLockedUntilLanding = false;
    CurrentWallClimbDistance = 0.0f;
    CurrentWallClimbTime = 0.0f;

    bSlideConsumedForInput = false;
    if (CharacterOwner != nullptr && (IsCrouching() || IsSliding()))
    {
        CharacterOwner->UnCrouch();
    }

    FVector CameraForwardXY = CharacterOwner->GetActorForwardVector().GetSafeNormal2D();
    if (const APlayerController* PC = Cast<APlayerController>(CharacterOwner->GetController()))
    {
        CameraForwardXY = PC->GetControlRotation().Vector().GetSafeNormal2D();
    }
    if (CameraForwardXY.IsNearlyZero())
    {
        CameraForwardXY = FVector::ForwardVector;
    }

    const float TargetHorizSpeed = FMath::Max(Velocity.Size2D(), FMath::Max(0.0f, ForwardBoost));
    const float BaseZ = FMath::Max(Velocity.Z, 0.0f);

    // Exit grapple/wall modes cleanly before setting bounce velocity so arrival clamps never dampen launch speed.
    if (MovementMode != MOVE_Falling)
    {
        SetMovementMode(MOVE_Falling);
    }

    Velocity.X = CameraForwardXY.X * TargetHorizSpeed;
    Velocity.Y = CameraForwardXY.Y * TargetHorizSpeed;
    Velocity.Z = BaseZ + FMath::Max(0.0f, UpwardBoost);

    constexpr float MaxBounceCombinedSpeed = 3500.0f;
    Velocity = Velocity.GetClampedToMaxSize(MaxBounceCombinedSpeed);
    ResetAirJumps();
}

void UParkourMovementComponent::ResetForRespawn()
{
    bGrappleExtending = false;
    GrappleExtendElapsed = 0.0f;
    GrappleTargetActor.Reset();
    GrappleTargetComponent.Reset();
    GrappleLocalOffset = FVector::ZeroVector;
    RecentGrappleTargetActor.Reset();
    PostGrappleGraceTimer = 0.0f;

    bIsWallMantling = false;
    WallMantleElapsed = 0.0f;
    bClimbLockedUntilLanding = false;
    CurrentWallClimbDistance = 0.0f;
    CurrentWallClimbTime = 0.0f;
    WallRunElapsed = 0.0f;
    CurrentWallComponent.Reset();
    LastDetachedWallComponent.Reset();

    bSlideInputHeld = false;
    bSlideConsumedForInput = false;
    bSprintInputHeld = false;
    RecoilFrictionBypassEndTime = -1000.0;

    if (CharacterOwner != nullptr)
    {
        CharacterOwner->UnCrouch();
    }

    Velocity = FVector::ZeroVector;
    ResetAirJumps();
    SetMovementMode(MOVE_Walking);
}

void UParkourMovementComponent::FireGrappleHook()
{
    if (bGrappleExtending || IsGrappling() || CharacterOwner == nullptr || GetWorld() == nullptr)
    {
        return;
    }

    FHitResult Hit;
    const bool bHit = TraceGrappleTarget(Hit, LastGrappleTraceStart, LastGrappleTraceEnd);

    if (!bHit || !IsValidGrappleHit(Hit))
    {
        if (bDebugEnabled && GEngine != nullptr)
        {
            const FString FailureReason = !bHit
                ? FString(TEXT("No collision hit"))
                : FString::Printf(TEXT("Hit %s is not grappleable"), *GetNameSafe(Hit.GetActor()));
            GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()) + 1, 2.0f, FColor::Yellow,
                FString::Printf(TEXT("Grapple failed: %s"), *FailureReason));
        }
        OnGrappleFailed.Broadcast();
        return;
    }

    const FParkourTuning& Tuning = GetTuning();
    AActor* HitActor = Hit.GetActor();
    const UCombatTargetComponent* CombatTarget = HitActor != nullptr ? HitActor->FindComponentByClass<UCombatTargetComponent>() : nullptr;
    USceneComponent* TrackedComp = (CombatTarget != nullptr && CombatTarget->GrappleAttachComponent != nullptr)
        ? CombatTarget->GrappleAttachComponent.Get()
        : static_cast<USceneComponent*>(Hit.GetComponent());

    GrappleTargetActor = HitActor;
    GrappleTargetComponent = TrackedComp;

    FVector InitialAnchor = Hit.ImpactPoint;
    if (CombatTarget != nullptr && (CombatTarget->GrappleAttachComponent != nullptr || CombatTarget->GrappleSocketName != NAME_None))
    {
        InitialAnchor = CombatTarget->GetGrappleAttachWorldLocation(Hit.ImpactPoint);
    }

    GrappleTarget = InitialAnchor;
    if (TrackedComp != nullptr)
    {
        GrappleLocalOffset = TrackedComp->GetComponentTransform().InverseTransformPosition(InitialAnchor);
    }
    else if (HitActor != nullptr)
    {
        GrappleLocalOffset = HitActor->GetActorTransform().InverseTransformPosition(InitialAnchor);
    }
    else
    {
        GrappleLocalOffset = FVector::ZeroVector;
    }

    PostGrappleGraceTimer = 0.0f;
    RecentGrappleTargetActor.Reset();

    const float Distance = FVector::Distance(LastGrappleTraceStart, GrappleTarget);
    GrappleExtendDuration = FMath::Clamp(
        Distance / FMath::Max(1.0f, Tuning.GrappleCastSpeed),
        Tuning.GrappleMinCastDuration,
        FMath::Max(Tuning.GrappleMinCastDuration, Tuning.GrappleMaxCastDuration));
    GrappleExtendElapsed = 0.0f;
    bGrappleExtending = true;
    OnGrappleCast.Broadcast(LastGrappleTraceStart, GrappleTarget);

    if (bDebugEnabled && GEngine != nullptr)
    {
        GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()) + 1, 2.0f, FColor::Cyan,
            TEXT("Grapple launched"));
    }
}

bool UParkourMovementComponent::UpdateDynamicGrappleTarget()
{
    AActor* TargetActor = GrappleTargetActor.Get();
    if (!IsValid(TargetActor) || TargetActor->IsActorBeingDestroyed())
    {
        ReleaseGrappleHookInternal(false);
        return false;
    }

    const UCombatTargetComponent* CombatTarget = TargetActor->FindComponentByClass<UCombatTargetComponent>();
    if (CombatTarget != nullptr && CombatTarget->IsTargetDead())
    {
        ReleaseGrappleHookInternal(false);
        return false;
    }

    if (CombatTarget != nullptr && (CombatTarget->GrappleAttachComponent != nullptr || CombatTarget->GrappleSocketName != NAME_None))
    {
        GrappleTarget = CombatTarget->GetGrappleAttachWorldLocation(GrappleTarget);
    }
    else if (USceneComponent* TrackedComp = GrappleTargetComponent.Get())
    {
        GrappleTarget = TrackedComp->GetComponentTransform().TransformPosition(GrappleLocalOffset);
    }
    else
    {
        GrappleTarget = TargetActor->GetActorTransform().TransformPosition(GrappleLocalOffset);
    }

    return true;
}

void UParkourMovementComponent::CompleteGrappleConnection()
{
    if (!bGrappleExtending || CharacterOwner == nullptr || GetWorld() == nullptr)
    {
        return;
    }
    if (!UpdateDynamicGrappleTarget())
    {
        return;
    }

    bGrappleExtending = false;
    GrappleConnectedTime = GetWorld()->GetTimeSeconds();
    if (bDebugEnabled && GEngine != nullptr)
    {
        GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()) + 1, 2.0f, FColor::Cyan,
            TEXT("Grapple connected"));
    }
    if (IsMovingOnGround())
    {
        SetMovementMode(MOVE_Falling);
    }
    SetParkourMode(ECustomMovementMode::CMOVE_Grapple);
    OnGrappleStarted.Broadcast(GrappleTarget);
}

bool UParkourMovementComponent::IsValidGrappleHit(const FHitResult& Hit) const
{
    if (!Hit.bBlockingHit || Hit.GetActor() == nullptr)
    {
        return false;
    }
    if (const UCombatTargetComponent* CombatTarget = Hit.GetActor()->FindComponentByClass<UCombatTargetComponent>())
    {
        return CombatTarget->bCanBeGrappled;
    }
    const UPrimitiveComponent* HitComponent = Hit.GetComponent();
    const bool bHasGrappleTag = Hit.GetActor()->ActorHasTag(GetTuning().GrapplePointTag) ||
        (HitComponent != nullptr && HitComponent->ComponentHasTag(GetTuning().GrapplePointTag));
    return !GetTuning().bRequireGrapplePointTag || bHasGrappleTag;
}

void UParkourMovementComponent::ReleaseGrappleHookInternal(bool bStartGraceTimer)
{
    if (bGrappleExtending)
    {
        bGrappleExtending = false;
        GrappleExtendElapsed = 0.0f;
        GrappleTargetActor.Reset();
        GrappleTargetComponent.Reset();
        GrappleLocalOffset = FVector::ZeroVector;
        return;
    }

    if (IsGrappling())
    {
        if (bStartGraceTimer && GrappleTargetActor.IsValid())
        {
            RecentGrappleTargetActor = GrappleTargetActor;
            PostGrappleGraceTimer = GetTuning().PostGrappleMeleeGraceDuration;
        }
        else if (!bStartGraceTimer)
        {
            RecentGrappleTargetActor.Reset();
            PostGrappleGraceTimer = 0.0f;
        }

        GrappleTargetActor.Reset();
        GrappleTargetComponent.Reset();
        GrappleLocalOffset = FVector::ZeroVector;
        SetMovementMode(MOVE_Falling);
    }
}

void UParkourMovementComponent::ReleaseGrappleHook()
{
    ReleaseGrappleHookInternal(true);
}

void UParkourMovementComponent::PhysGrapple(float DeltaTime, int32 Iterations)
{
    if (CharacterOwner == nullptr || UpdatedComponent == nullptr)
    {
        return;
    }
    if (!UpdateDynamicGrappleTarget())
    {
        return;
    }

    const FParkourTuning& Tuning = GetTuning();
    const FVector ToTarget = GrappleTarget - UpdatedComponent->GetComponentLocation();
    const float Distance = ToTarget.Size();
    if (Distance <= Tuning.GrappleReleaseDistance)
    {
        // Damp exit speed on arrival so reaching the grapple point does not fling the player past it.
        Velocity = Velocity.GetClampedToMaxSize(FMath::Min(Tuning.MaxWalkSpeed * 0.5f, 450.0f));
        ReleaseGrappleHook();
        return;
    }

    const FVector Direction = ToTarget / Distance;
    const float SlowdownRange = FMath::Max(Tuning.GrappleReleaseDistance * 2.5f, 350.0f);
    const float ArrivalAlpha = FMath::Clamp(
        (Distance - Tuning.GrappleReleaseDistance) / FMath::Max(1.0f, SlowdownRange - Tuning.GrappleReleaseDistance),
        0.35f, 1.0f);
    const FVector DesiredVelocity = Direction * (Tuning.GrappleMaxSpeed * ArrivalAlpha);
    Velocity = FMath::VInterpConstantTo(Velocity, DesiredVelocity, DeltaTime, Tuning.GrappleAcceleration);

    const FVector Delta = Velocity * DeltaTime;
    FHitResult Hit;
    SafeMoveUpdatedComponent(Delta, UpdatedComponent->GetComponentQuat(), true, Hit);
    if (Hit.IsValidBlockingHit())
    {
        if (Hit.GetActor() != nullptr && Hit.GetActor() == GrappleTargetActor.Get())
        {
            Velocity = Velocity.GetClampedToMaxSize(FMath::Min(Tuning.MaxWalkSpeed * 0.4f, 350.0f));
            ReleaseGrappleHook();
            return;
        }

        SlideAlongSurface(Delta, 1.0f - Hit.Time, Hit.Normal, Hit, true);
        if (FVector::DotProduct(Velocity, Hit.Normal) < 0.0f)
        {
            Velocity = FVector::VectorPlaneProject(Velocity, Hit.Normal);
        }
    }
}

void UParkourMovementComponent::MoveSwept(const FVector& Delta, float DeltaTime, int32 Iterations)
{
    if (UpdatedComponent == nullptr || Delta.IsNearlyZero())
    {
        return;
    }

    FHitResult Hit;
    SafeMoveUpdatedComponent(Delta, UpdatedComponent->GetComponentQuat(), true, Hit);
    if (Hit.IsValidBlockingHit())
    {
        SlideAlongSurface(Delta, 1.0f - Hit.Time, Hit.Normal, Hit, true);
        if (IsSliding() && FVector::DotProduct(Velocity, Hit.Normal) < 0.0f)
        {
            Velocity = FVector::VectorPlaneProject(Velocity, Hit.Normal);
        }
        else if (IsWallClimbing() && FVector::DotProduct(Hit.Normal, WallNormal) > 0.7f)
        {
            Velocity = FVector::ZeroVector;
        }
    }
}

void UParkourMovementComponent::ResetAirJumps()
{
    RemainingAirJumps = 1;
}

void UParkourMovementComponent::DrawParkourDebug() const
{
    UWorld* World = GetWorld();
    if (World == nullptr)
    {
        return;
    }

    DrawDebugLine(World, LastWallTraceStart, LastWallTraceEnd, IsWallRunning() ? FColor::Green : FColor::Red, false, 0.05f, 0, 1.5f);
    DrawDebugLine(World, LastGrappleTraceStart, LastGrappleTraceEnd, IsGrappling() ? FColor::Cyan : FColor::Yellow, false, 0.05f, 0, 1.5f);
    if (GEngine != nullptr)
    {
        GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), 0.0f, FColor::White, GetMovementStateDebugString());
    }
}
