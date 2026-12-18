// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/EngineTypes.h"
#include "ParkourConfigDataAsset.generated.h"

USTRUCT(BlueprintType)
struct FParkourTuning
{
    GENERATED_BODY()

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Movement", meta=(ClampMin="0.0"))
    float MaxWalkSpeed = 900.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Movement", meta=(ClampMin="0.0"))
    float SprintSpeed = 1200.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Movement", meta=(ClampMin="0.0"))
    float MaxCrouchSpeed = 350.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Movement", meta=(ClampMin="0.0"))
    float MaxAcceleration = 6000.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Movement", meta=(ClampMin="0.0", ClampMax="1.0"))
    float AirControl = 0.8f;

    /** Gravity multiplier applied to CharacterMovement GravityScale (1.0 = default UE gravity; higher = faster/snappier falling). */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Movement", meta=(ClampMin="0.1", ClampMax="5.0"))
    float Gravity = 1.65f;

    /** Apex height (cm) for the first (ground or slide) jump. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Movement", meta=(ClampMin="10.0", Units="cm"))
    float FirstJumpHeight = 120.0f;

    /** Apex height (cm) for the second (mid-air double) jump. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Movement", meta=(ClampMin="10.0", Units="cm"))
    float SecondJumpHeight = 110.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slide", meta=(ClampMin="0.0"))
    float MinSlideEntrySpeed = 450.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slide", meta=(ClampMin="0.0"))
    float MinSlideExitSpeed = 250.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slide", meta=(ClampMin="0.0"))
    float SlideImpulse = 120.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slide", meta=(ClampMin="0.0"))
    float SlideImpulseCooldown = 0.35f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slide", meta=(ClampMin="0.0"))
    float SlideFriction = 0.15f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slide", meta=(ClampMin="0.0"))
    float SlideBrakingDeceleration = 550.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slide", meta=(ClampMin="0.0", ClampMax="1.0"))
    float SlideControl = 0.05f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slide", meta=(ClampMin="1.0"))
    float SlideCapsuleHalfHeight = 56.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slide", meta=(ClampMin="0.0"))
    float CapsuleHeightInterpSpeed = 12.0f;

    /** Enables slope acceleration downhill and deceleration uphill for ground movement and sliding. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slope")
    bool bEnableSlopePhysics = true;

    /** Minimum floor tilt angle (degrees) before slope acceleration/deceleration engages (ignores tiny mesh seams). */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slope", meta=(ClampMin="1.0", ClampMax="30.0", Units="deg"))
    float MinSlopeAngleDeg = 5.0f;

    /** Multiplier applied to flat speed when moving downhill while walking/sprinting/crouching (scaled by slope grade). */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slope", meta=(ClampMin="0.0"))
    float WalkSlopeDownhillSpeedBonusScale = 1.25f;

    /** Gravity-along-slope multiplier that accelerates walking/sprinting/crouching players downhill past flat speed. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slope", meta=(ClampMin="0.0"))
    float WalkSlopeDownhillAccelMultiplier = 1.15f;

    /** Penalty factor reducing max speed when moving uphill while walking/sprinting/crouching (scaled by slope grade). */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slope", meta=(ClampMin="0.0", ClampMax="2.0"))
    float WalkSlopeUphillSpeedPenaltyScale = 0.90f;

    /** Gravity-along-slope multiplier adding extra deceleration when moving or coasting uphill on foot. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slope", meta=(ClampMin="0.0"))
    float WalkSlopeUphillDecelMultiplier = 1.25f;

    /** Minimum multiplier applied to flat max speed on the steepest walkable uphill slopes. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slope", meta=(ClampMin="0.1", ClampMax="1.0"))
    float MinUphillSpeedMultiplier = 0.40f;

    /** Deceleration applied when carrying downhill overspeed back onto flat ground or into an uphill cap while walking/sprinting. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slope", meta=(ClampMin="0.0"))
    float SlopeOverspeedBleedDeceleration = 900.0f;

    /** Gravity-along-slope multiplier when sliding downhill. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slope", meta=(ClampMin="0.0"))
    float SlideSlopeDownhillAccelMultiplier = 1.65f;

    /** Gravity-along-slope multiplier resisting uphill sliding in addition to SlideBrakingDeceleration. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slope", meta=(ClampMin="0.0"))
    float SlideSlopeUphillDecelMultiplier = 1.75f;

    /** Maximum speed reachable from downhill slope acceleration (walking or sliding). */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Slope", meta=(ClampMin="500.0"))
    float MaxSlopeSpeed = 2400.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wall Run", meta=(ClampMin="0.0"))
    float MinWallRunSpeed = 450.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wall Run", meta=(ClampMin="0.0"))
    float WallRunSpeed = 1400.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wall Run", meta=(ClampMin="0.0"))
    float WallRunGravityScale = 0.25f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wall Run", meta=(ClampMin="0.0"))
    float WallRunStickForce = 100.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wall Run", meta=(ClampMin="0.0"))
    float WallRunTraceDistance = 90.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wall Run", meta=(ClampMin="0.0", ClampMax="1.0"))
    float MaxRunnableWallNormalZ = 0.2f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wall Run", meta=(ClampMin="0.0"))
    float WallRunReattachCooldown = 0.25f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wall Run", meta=(ClampMin="0.0"))
    float MaxWallRunDuration = 2.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wall Run", meta=(ClampMin="0.0"))
    float WallJumpOutwardForce = 500.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wall Run", meta=(ClampMin="0.0"))
    float WallJumpUpwardForce = 600.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wall Climb", meta=(ClampMin="0.0"))
    float WallClimbSpeed = 300.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wall Climb", meta=(ClampMin="0.0"))
    float MaxWallClimbHeight = 275.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wall Climb", meta=(ClampMin="0.0"))
    float MaxWallClimbDuration = 1.1f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wall Climb", meta=(ClampMin="0.0", ClampMax="180.0"))
    float WallClimbFacingAngle = 45.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wall Climb", meta=(ClampMin="0.0"))
    float WallClimbTraceDistance = 100.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wall Climb", meta=(ClampMin="0.0"))
    float LedgeVaultUpwardForce = 420.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wall Climb", meta=(ClampMin="0.0"))
    float LedgeVaultForwardForce = 300.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple", meta=(ClampMin="0.0"))
    float MaxGrappleRange = 2500.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple", meta=(ClampMin="0.0"))
    float GrappleAcceleration = 3200.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple", meta=(ClampMin="0.0"))
    float GrappleMaxSpeed = 1450.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple", meta=(ClampMin="0.0"))
    float GrappleReleaseDistance = 160.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple", meta=(ClampMin="0.0"))
    float GrappleReleaseUpwardBoost = 0.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple", meta=(ClampMin="100.0"))
    float GrappleCastSpeed = 8500.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple", meta=(ClampMin="0.0"))
    float GrappleMinCastDuration = 0.06f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple", meta=(ClampMin="0.0"))
    float GrappleMaxCastDuration = 0.28f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple")
    TEnumAsByte<ECollisionChannel> GrappleTraceChannel = ECC_Visibility;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple")
    bool bRequireGrapplePointTag = true;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple")
    FName GrapplePointTag = TEXT("GrapplePoint");

    /** Forgiving grace window after grapple release/arrival during which melee still grants a grapple bounce. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Melee", meta=(ClampMin="0.0", Units="s"))
    float PostGrappleMeleeGraceDuration = 0.35f;

    /** Maximum sphere trace distance for quick melee attacks. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Melee", meta=(ClampMin="50.0", Units="cm"))
    float MeleeRange = 210.0f;

    /** Sweep sphere radius for quick melee attacks. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Melee", meta=(ClampMin="5.0", Units="cm"))
    float MeleeRadius = 55.0f;

    /** Minimum time between quick melee swings. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Melee", meta=(ClampMin="0.05", Units="s"))
    float MeleeCooldown = 0.45f;

    /** Base damage dealt by standard quick melee hits. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Melee", meta=(ClampMin="0.0"))
    float BaseMeleeDamage = 45.0f;

    /** Bonus damage dealt when meleeing a bounce-eligible target mid-grapple, airborne, or in post-grapple grace. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Melee", meta=(ClampMin="0.0"))
    float GrappleMeleeDamage = 100.0f;

    /** Upward Z velocity applied on a grapple-melee bounce after clamping downward velocity to zero. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Melee", meta=(ClampMin="0.0"))
    float MeleeBounceUpwardBoost = 920.0f;

    /** Minimum horizontal forward velocity along camera XY preserved/applied on a melee bounce. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Melee", meta=(ClampMin="0.0"))
    float MeleeBounceForwardBoost = 500.0f;

    /** Real-time hitstop duration on bounce melee impact before restoring GlobalTimeDilation to 1.0. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Melee", meta=(ClampMin="0.0", Units="s"))
    float MeleeHitstopDuration = 0.04f;

    /** If true, holding Crouch/Slide while grappling and meleeing suppresses the upward/forward melee bounce boost. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Melee")
    bool bSuppressMeleeBounceWhenCrouching = true;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera")
    float BaseFieldOfView = 70.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera", meta=(ClampMin="0.0"))
    float SpeedFOVScale = 0.006f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera", meta=(ClampMin="0.0"))
    float MaxAdditionalFOV = 12.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera", meta=(ClampMin="0.0"))
    float CameraFOVInterpSpeed = 5.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera", meta=(ClampMin="0.0"))
    float WallRunCameraRoll = 10.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera", meta=(ClampMin="0.0"))
    float CameraRollInterpSpeed = 8.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera")
    float SlideCameraDrop = 12.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera", meta=(ClampMin="-15.0", ClampMax="15.0"))
    float SlideCameraPitch = -4.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera", meta=(ClampMin="-15.0", ClampMax="15.0"))
    float SlideCameraRoll = 3.0f;

    /** Downward Z camera dip cm per (cm/s) of downward landing impact speed above MinLandingDipSpeedZ. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera|Landing", meta=(ClampMin="0.0"))
    float LandingDipScale = 0.014f;

    /** Minimum downward impact speed (cm/s) required before landing camera dip triggers. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera|Landing", meta=(ClampMin="0.0"))
    float MinLandingDipSpeedZ = 220.0f;

    /** Maximum downward camera Z compression (cm) on heavy falls. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera|Landing", meta=(ClampMin="0.0", Units="cm"))
    float MaxLandingDipZ = 22.0f;

    /** Maximum forward pitch nod (degrees) on heavy landing impacts. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera|Landing", meta=(ClampMin="0.0", Units="deg"))
    float MaxLandingPitchDeg = 5.2f;

    /** Damped spring recovery speed for landing camera compression and pitch nod. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera|Landing", meta=(ClampMin="1.0"))
    float LandingSpringSpeed = 14.0f;

    /** Subtle lateral camera roll tilt (degrees) when strafing left/right. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera|Feel", meta=(ClampMin="0.0", ClampMax="8.0", Units="deg"))
    float StrafeCameraRollDeg = 1.6f;

    /** Vertical ground walk/sprint headbob amplitude (cm). Disabled while sliding/wall-running/airborne. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera|Feel", meta=(ClampMin="0.0", Units="cm"))
    float HeadbobAmplitude = 1.35f;

    /** Base ground headbob step frequency. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera|Feel", meta=(ClampMin="1.0"))
    float HeadbobFrequency = 10.5f;

    /** Transient FOV impulse on ground/wall jump. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera|Feel")
    float JumpFOVKick = 2.4f;

    /** Transient FOV impulse on mid-air double jump. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera|Feel")
    float AirJumpFOVKick = 3.8f;

    /** Transient FOV impulse on slide entry burst. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera|Feel")
    float SlideFOVKick = 3.8f;

    /** Transient FOV impulse when grapple hook latches and pulls. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera|Feel")
    float GrappleLatchFOVKick = 4.6f;

    /** Secondary Z-velocity lag factor applied to WeaponHoldPoint so held weapons feel physically weighted. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera|Feel", meta=(ClampMin="0.0"))
    float WeaponVelocityLagScale = 0.0045f;

    /** Maximum vertical weapon lag offset (cm). */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Camera|Feel", meta=(ClampMin="0.0", Units="cm"))
    float MaxWeaponVelocityLagZ = 5.0f;
};

UCLASS(BlueprintType)
class ASCENSION_API UParkourConfigDataAsset : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Parkour")
    FParkourTuning Tuning;
};
