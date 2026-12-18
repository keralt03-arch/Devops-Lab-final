// Copyright Epic Games, Inc. All Rights Reserved.

#include "AscensionCharacter.h"
#include "AscensionBossBase.h"
#include "AscensionCloudSubsystem.h"
#include "AscensionHUD.h"
#include "AscensionVFXHelper.h"
#include "CombatTargetComponent.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"
#include "EnhancedInputComponent.h"
#include "InputCoreTypes.h"
#include "InputActionValue.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "WeaponBase.h"
#include "WeaponSwapComponent.h"
#include "Ascension.h"

namespace
{
	FAutoConsoleCommand ToggleParkourDebugCommand(
		TEXT("Ascension.ToggleParkourDebug"),
		TEXT("Toggles parkour trace and movement-state debug display."),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			if (GEngine == nullptr)
			{
				return;
			}

			for (const FWorldContext& WorldContext : GEngine->GetWorldContexts())
			{
				UWorld* World = WorldContext.World();
				if (World == nullptr || !World->IsGameWorld())
				{
					continue;
				}

				for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
				{
					APlayerController* PlayerController = It->Get();
					AAscensionCharacter* Character = PlayerController != nullptr
						? Cast<AAscensionCharacter>(PlayerController->GetPawn())
						: nullptr;
					if (Character != nullptr)
					{
						Character->ToggleParkourDebug();
					}
				}
			}
		}));

	FAutoConsoleCommand DamagePlayerCommand(
		TEXT("Ascension.DamagePlayer"),
		TEXT("Applies damage to the local player character. Usage: Ascension.DamagePlayer <Amount>"),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			if (GEngine == nullptr)
			{
				return;
			}
			const float DamageAmount = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 25.0f;
			for (const FWorldContext& WorldContext : GEngine->GetWorldContexts())
			{
				UWorld* World = WorldContext.World();
				if (World == nullptr || !World->IsGameWorld())
				{
					continue;
				}
				for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
				{
					APlayerController* PlayerController = It->Get();
					AAscensionCharacter* Character = PlayerController != nullptr
						? Cast<AAscensionCharacter>(PlayerController->GetPawn())
						: nullptr;
					if (Character != nullptr)
					{
						UGameplayStatics::ApplyDamage(Character, DamageAmount, nullptr, nullptr, UDamageType::StaticClass());
					}
				}
			}
		}));

	FAutoConsoleCommand RespawnPlayerCommand(
		TEXT("Ascension.Respawn"),
		TEXT("Respawns the local player character at the last checkpoint."),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			if (GEngine == nullptr)
			{
				return;
			}
			for (const FWorldContext& WorldContext : GEngine->GetWorldContexts())
			{
				UWorld* World = WorldContext.World();
				if (World == nullptr || !World->IsGameWorld())
				{
					continue;
				}
				for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
				{
					APlayerController* PlayerController = It->Get();
					AAscensionCharacter* Character = PlayerController != nullptr
						? Cast<AAscensionCharacter>(PlayerController->GetPawn())
						: nullptr;
					if (Character != nullptr)
					{
						Character->RespawnAtCheckpoint();
					}
				}
			}
		}));

	FAutoConsoleCommand ToggleGodModeCommand(
		TEXT("Ascension.ToggleGodMode"),
		TEXT("Toggles GodMode invulnerability for the local player character."),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			if (GEngine == nullptr)
			{
				return;
			}
			for (const FWorldContext& WorldContext : GEngine->GetWorldContexts())
			{
				UWorld* World = WorldContext.World();
				if (World == nullptr || !World->IsGameWorld())
				{
					continue;
				}
				for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
				{
					APlayerController* PlayerController = It->Get();
					AAscensionCharacter* Character = PlayerController != nullptr
						? Cast<AAscensionCharacter>(PlayerController->GetPawn())
						: nullptr;
					if (Character != nullptr)
					{
						Character->ToggleGodMode();
					}
				}
			}
		}));
}

AAscensionCharacter::AAscensionCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UParkourMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(55.f, 96.0f);
	
	// Create the first person mesh that will be viewed only by this character's owner (cleared for custom model slot)
	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("First Person Mesh"));

	FirstPersonMesh->SetupAttachment(GetMesh());
	FirstPersonMesh->SetSkeletalMeshAsset(nullptr);
	FirstPersonMesh->SetAnimInstanceClass(nullptr);
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->SetVisibility(false, true);
	FirstPersonMesh->SetHiddenInGame(true, true);
	FirstPersonMesh->SetCastShadow(false);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(FName("NoCollision"));

	// Create the Camera Component	
	FirstPersonCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("First Person Camera"));
    FirstPersonCameraComponent->SetupAttachment(GetCapsuleComponent());
	FirstPersonCameraComponent->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, 64.0f), FRotator::ZeroRotator);
	FirstPersonCameraComponent->bUsePawnControlRotation = true;
	FirstPersonCameraComponent->bEnableFirstPersonFieldOfView = true;
	FirstPersonCameraComponent->bEnableFirstPersonScale = true;
	FirstPersonCameraComponent->FirstPersonFieldOfView = 70.0f;
	FirstPersonCameraComponent->FirstPersonScale = 0.6f;

	// Clear third-person skeletal mannequin so user can add their custom player model later
	GetMesh()->SetSkeletalMeshAsset(nullptr);
	GetMesh()->SetAnimInstanceClass(nullptr);
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->SetVisibility(false, true);
	GetMesh()->SetHiddenInGame(true, true);
	GetMesh()->SetCastShadow(false);
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	BlankCapsuleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Blank Capsule Mesh"));
	BlankCapsuleMesh->SetupAttachment(GetCapsuleComponent());
	BlankCapsuleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BlankCapsuleMesh->SetOwnerNoSee(true);
	BlankCapsuleMesh->SetCastShadow(true);
	BlankCapsuleMesh->SetRelativeScale3D(FVector(0.68f, 0.68f, 1.92f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BlankCylFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (BlankCylFinder.Succeeded())
	{
		BlankCapsuleMesh->SetStaticMesh(BlankCylFinder.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BlankMatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (BlankMatFinder.Succeeded())
	{
		BlankCapsuleMesh->SetMaterial(0, BlankMatFinder.Object);
	}

	ParkourComp = Cast<UParkourMovementComponent>(GetCharacterMovement());

	// Configure character movement
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	GetCharacterMovement()->AirControl = 0.5f;

	GrappleRopeMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Grapple Rope Mesh"));
	GrappleRopeMesh->SetupAttachment(GetCapsuleComponent());
	GrappleRopeMesh->SetUsingAbsoluteLocation(true);
	GrappleRopeMesh->SetUsingAbsoluteRotation(true);
	GrappleRopeMesh->SetUsingAbsoluteScale(true);
	GrappleRopeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GrappleRopeMesh->SetCastShadow(false);
	GrappleRopeMesh->SetAffectDynamicIndirectLighting(false);
	GrappleRopeMesh->SetAffectDistanceFieldLighting(false);
	GrappleRopeMesh->SetBoundsScale(10.0f);
	GrappleRopeMesh->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> RopeCubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (RopeCubeMesh.Succeeded())
	{
		GrappleRopeMesh->SetStaticMesh(RopeCubeMesh.Object);
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RopeMaterial(TEXT("/Game/FirstPerson/M_GrappleRope.M_GrappleRope"));
	if (RopeMaterial.Succeeded())
	{
		GrappleRopeMesh->SetMaterial(0, RopeMaterial.Object);
	}

	WeaponHoldPoint = CreateDefaultSubobject<USceneComponent>(TEXT("Weapon Hold Point"));
	WeaponHoldPoint->SetupAttachment(FirstPersonCameraComponent);
	WeaponHoldPoint->SetRelativeLocationAndRotation(FVector(42.0f, 20.0f, -18.0f), FRotator::ZeroRotator);

	WeaponSwapComp = CreateDefaultSubobject<UWeaponSwapComponent>(TEXT("Weapon Swap Component"));

	KatanaPivot = CreateDefaultSubobject<USceneComponent>(TEXT("Katana Pivot"));
	KatanaPivot->SetupAttachment(FirstPersonCameraComponent);
	KatanaPivot->SetRelativeLocationAndRotation(FVector(36.0f, 0.0f, -10.0f), FRotator::ZeroRotator);

	KatanaMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Katana Mesh"));
	KatanaMesh->SetupAttachment(KatanaPivot);
	KatanaMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	KatanaMesh->SetOnlyOwnerSee(true);
	KatanaMesh->SetCastShadow(false);
	KatanaMesh->SetAffectDynamicIndirectLighting(false);
	KatanaMesh->SetAffectDistanceFieldLighting(false);
	KatanaMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	KatanaMesh->SetVisibility(false);
	if (RopeCubeMesh.Succeeded())
	{
		// Safe placeholder until SM_AscensionKatana is assigned or loaded in BeginPlay.
		KatanaMesh->SetStaticMesh(RopeCubeMesh.Object);
		KatanaMesh->SetRelativeScale3D(FVector(0.85f, 0.05f, 0.02f));
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> MeleeWhooshFinder(TEXT("/Engine/VREditor/Sounds/UI/Laser_Pull.Laser_Pull"));
	if (MeleeWhooshFinder.Succeeded())
	{
		MeleeWhooshSFX = MeleeWhooshFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> MeleeImpactFinder(TEXT("/Engine/VREditor/Sounds/UI/Laser_Push.Laser_Push"));
	if (MeleeImpactFinder.Succeeded())
	{
		MeleeImpactSFX = MeleeImpactFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> GrappleConnectFinder(TEXT("/Engine/VREditor/Sounds/VR_grab_Cue.VR_grab_Cue"));
	if (GrappleConnectFinder.Succeeded())
	{
		GrappleConnectSFX = GrappleConnectFinder.Object;
	}

	PrimaryActorTick.bCanEverTick = true;
}

void AAscensionCharacter::BeginPlay()
{
	Super::BeginPlay();
   if (FirstPersonMesh != nullptr)
	{
		FirstPersonMesh->SetSkeletalMeshAsset(nullptr);
		FirstPersonMesh->SetAnimInstanceClass(nullptr);
		FirstPersonMesh->SetVisibility(false, true);
		FirstPersonMesh->SetHiddenInGame(true, true);
	}
	if (GetMesh() != nullptr)
	{
		GetMesh()->SetSkeletalMeshAsset(nullptr);
		GetMesh()->SetAnimInstanceClass(nullptr);
		GetMesh()->SetVisibility(false, true);
		GetMesh()->SetHiddenInGame(true, true);
	}
	if (FirstPersonCameraComponent != nullptr)
	{
        CameraBaseRelativeLocation = FirstPersonCameraComponent->GetRelativeLocation();
        SmoothedCameraOffsetRotation = FRotator::ZeroRotator;
		FirstPersonCameraComponent->ClearAdditiveOffset();
		SmoothedFieldOfView = ParkourComp != nullptr ? ParkourComp->GetTuning().BaseFieldOfView : 70.0f;
		FirstPersonCameraComponent->SetFieldOfView(SmoothedFieldOfView);
	}
	if (ParkourComp != nullptr)
	{
		ParkourComp->OnWallRunStarted.AddUniqueDynamic(this, &AAscensionCharacter::HandleWallRunStarted);
		ParkourComp->OnWallRunEnded.AddUniqueDynamic(this, &AAscensionCharacter::HandleWallRunEnded);
		ParkourComp->OnGrappleStarted.AddUniqueDynamic(this, &AAscensionCharacter::HandleGrappleStarted);
		ParkourComp->OnGrappleEnded.AddUniqueDynamic(this, &AAscensionCharacter::HandleGrappleEnded);
		ParkourComp->OnGrappleCast.AddUniqueDynamic(this, &AAscensionCharacter::HandleGrappleCast);
		ParkourComp->OnJumpExecuted.AddUniqueDynamic(this, &AAscensionCharacter::HandleJumpExecuted);
		ParkourComp->OnSlideStarted.AddUniqueDynamic(this, &AAscensionCharacter::HandleSlideStarted);
		ParkourComp->OnSlideEnded.AddUniqueDynamic(this, &AAscensionCharacter::HandleSlideEnded);
		ParkourComp->OnLedgeMantled.AddUniqueDynamic(this, &AAscensionCharacter::HandleLedgeMantled);
		ParkourComp->SetDebugEnabled(bShowParkourDebug);
	}
	if (KatanaMesh != nullptr)
	{
		if (KatanaStaticMesh == nullptr)
		{
			KatanaStaticMesh = Cast<UStaticMesh>(StaticLoadObject(
				UStaticMesh::StaticClass(),
				nullptr,
				TEXT("/Game/FirstPerson/Meshes/SM_AscensionKatana.SM_AscensionKatana")));
		}
		if (KatanaStaticMesh != nullptr)
		{
			KatanaMesh->SetStaticMesh(KatanaStaticMesh.Get());
			KatanaMesh->SetRelativeScale3D(FVector::OneVector);
		}
		KatanaMesh->SetCastShadow(false);
		KatanaMesh->SetAffectDynamicIndirectLighting(false);
		KatanaMesh->SetAffectDistanceFieldLighting(false);
		KatanaMesh->SetVisibility(false);
	}
	if (GrappleRopeMesh != nullptr)
	{
		constexpr int32 GrappleRopeSegments = 24;
		if (GrappleRopeMesh->GetInstanceCount() == 0)
		{
			for (int32 SegmentIndex = 0; SegmentIndex < GrappleRopeSegments; ++SegmentIndex)
			{
				GrappleRopeMesh->AddInstance(FTransform::Identity, true);
			}
		}
		if (UMaterialInterface* BaseMaterial = GrappleRopeMesh->GetMaterial(0))
		{
			GrappleRopeMID = GrappleRopeMesh->CreateDynamicMaterialInstance(0, BaseMaterial);
		}
		GrappleRopeMesh->SetVisibility(false);
	}
	if (WeaponSwapComp != nullptr)
	{
		WeaponSwapComp->SetWeaponHoldPoint(WeaponHoldPoint.Get());
	}

	CurrentHealth = MaxHealth;
	bIsDead = false;
	LastCheckpointTransform = GetActorTransform();
	ResetRunStats();
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);

	if (AmbientFacilityLoopSFX != nullptr)
	{
		AmbientLoopAudioComp = UGameplayStatics::SpawnSound2D(this, AmbientFacilityLoopSFX.Get(), 0.22f, 1.0f, 0.0f, nullptr, false, false);
	}

	if (UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this))
	{
		Cloud->StartNewRun(true);
	}
}

void AAscensionCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearHitstop();
	StopLoopingMovementAudio();
	if (AmbientLoopAudioComp != nullptr)
	{
		AmbientLoopAudioComp->Stop();
		AmbientLoopAudioComp = nullptr;
	}
	SetBossCinematicState(false, nullptr);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RespawnTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void AAscensionCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (ParkourComp != nullptr)
	{
		ParkourComp->SetDebugEnabled(bShowParkourDebug);
	}
	UpdateGrappleRopeVisual();
	UpdateKatanaSlashAnimation(DeltaSeconds);
	UpdateMovementAudioAndVFX(DeltaSeconds);

	const float CurrentSpeed2D = GetCurrentSpeed2D();
	if (!bIsDead && !bInBossCinematic && LockedClearTimeSeconds < 0.0f)
	{
		PeakSpeedCmS = FMath::Max(PeakSpeedCmS, CurrentSpeed2D);
	}

	if (ParkourComp != nullptr && (ParkourComp->IsFalling() || ParkourComp->IsGrappling() || ParkourComp->IsWallRunning() || ParkourComp->IsWallClimbing()))
	{
		LastAirborneVelocityZ = GetVelocity().Z;
	}

	if (FirstPersonCameraComponent == nullptr)
	{
		return;
	}

	if (bInBossCinematic && CinematicFocusActor.IsValid())
	{
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			const FVector CamLoc = FirstPersonCameraComponent->GetComponentLocation();
			const FVector FocusPoint = CinematicFocusActor->GetActorLocation() + FVector(0.0f, 0.0f, 175.0f);
			const FVector ToTarget = FocusPoint - CamLoc;
			if (!ToTarget.IsNearlyZero())
			{
				FRotator DesiredAim = ToTarget.Rotation();
				DesiredAim.Pitch = FMath::ClampAngle(DesiredAim.Pitch, -65.0f, 65.0f);
				DesiredAim.Roll = 0.0f;
				PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), DesiredAim, DeltaSeconds, 5.5f));
			}
		}
	}

	const FParkourTuning& Tuning = ParkourComp != nullptr ? ParkourComp->GetTuning() : FParkourTuning();
	const bool bSliding = ParkourComp != nullptr && ParkourComp->IsSliding();
	const bool bWallRunning = ParkourComp != nullptr && ParkourComp->IsWallRunning();
	const bool bOnGroundWalking = ParkourComp != nullptr && ParkourComp->IsMovingOnGround() && !bSliding;

	const float SpeedFOV = FMath::Clamp((CurrentSpeed2D - Tuning.MaxWalkSpeed) * Tuning.SpeedFOVScale, 0.0f, Tuning.MaxAdditionalFOV);
	FOVImpulseOffset = FMath::FInterpTo(FOVImpulseOffset, 0.0f, DeltaSeconds, 8.5f);
	const float TargetFOV = Tuning.BaseFieldOfView + SpeedFOV + FOVImpulseOffset;
	SmoothedFieldOfView = FMath::FInterpTo(SmoothedFieldOfView, TargetFOV, DeltaSeconds, Tuning.CameraFOVInterpSpeed);
	FirstPersonCameraComponent->SetFieldOfView(SmoothedFieldOfView);

	// Lateral strafe roll (suppressed while wall-running so wall-run tilt stays pure)
	float DesiredStrafeRoll = 0.0f;
	if (!bWallRunning && !bInBossCinematic)
	{
		const float LateralSpeed = FVector::DotProduct(GetVelocity(), GetActorRightVector());
		const float LateralFrac = FMath::Clamp(LateralSpeed / FMath::Max(100.0f, Tuning.MaxWalkSpeed), -1.0f, 1.0f);
		DesiredStrafeRoll = LateralFrac * Tuning.StrafeCameraRollDeg;
	}
	SmoothedStrafeRoll = FMath::FInterpTo(SmoothedStrafeRoll, DesiredStrafeRoll, DeltaSeconds, 9.5f);

	// Spring-damped landing Z compression & forward pitch nod recovery
	const float SpringSpeed = FMath::Max(4.0f, Tuning.LandingSpringSpeed);
	const float SpringStiffness = SpringSpeed * SpringSpeed * 1.15f;
	const float SpringDamping = 2.0f * SpringSpeed;
	LandingDipVelocityZ += (-SpringStiffness * LandingDipOffsetZ - SpringDamping * LandingDipVelocityZ) * FMath::Min(DeltaSeconds, 0.05f);
	LandingDipOffsetZ += LandingDipVelocityZ * FMath::Min(DeltaSeconds, 0.05f);
	if (FMath::Abs(LandingDipOffsetZ) < 0.02f && FMath::Abs(LandingDipVelocityZ) < 0.2f)
	{
		LandingDipOffsetZ = 0.0f;
		LandingDipVelocityZ = 0.0f;
	}
	LandingPitchNod = FMath::FInterpTo(LandingPitchNod, 0.0f, DeltaSeconds, SpringSpeed * 0.85f);

	// Ground walk/sprint headbob + synchronized footstep cues
	FVector DesiredHeadbob = FVector::ZeroVector;
	if (bOnGroundWalking && !bInBossCinematic && !bIsDead && CurrentSpeed2D > 95.0f && Tuning.HeadbobAmplitude > 0.0f)
	{
		const float SpeedNorm = FMath::Clamp(CurrentSpeed2D / FMath::Max(100.0f, Tuning.SprintSpeed), 0.2f, 1.25f);
		HeadbobPhase += DeltaSeconds * Tuning.HeadbobFrequency * (0.68f + 0.55f * SpeedNorm);
		DesiredHeadbob.Z = FMath::Sin(HeadbobPhase * 2.0f) * (Tuning.HeadbobAmplitude * SpeedNorm);
		DesiredHeadbob.Y = FMath::Cos(HeadbobPhase) * (Tuning.HeadbobAmplitude * 0.55f * SpeedNorm);

		const int32 CurrentHalfCycle = FMath::FloorToInt(HeadbobPhase / PI);
		if (CurrentHalfCycle > LastFootstepHalfCycle)
		{
			LastFootstepHalfCycle = CurrentHalfCycle;
			if (FootstepSFX != nullptr)
			{
				const float StepVol = FMath::Clamp(0.22f + SpeedNorm * 0.28f, 0.2f, 0.55f);
				UGameplayStatics::PlaySoundAtLocation(this, FootstepSFX.Get(), GetActorLocation() - FVector(0.0f, 0.0f, 85.0f), StepVol, FMath::RandRange(0.93f, 1.08f));
			}
			if (FootstepDustVFX != nullptr && CurrentSpeed2D > Tuning.MaxWalkSpeed * 0.72f)
			{
				UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(
					this,
					FootstepDustVFX.Get(),
					GetActorLocation() - FVector(0.0f, 0.0f, 88.0f),
					GetActorRotation(),
					FVector(0.55f));
			}
		}
	}
	else
	{
		HeadbobPhase = 0.0f;
		LastFootstepHalfCycle = 0;
	}
	HeadbobCameraOffset = FMath::VInterpTo(HeadbobCameraOffset, DesiredHeadbob, DeltaSeconds, 14.0f);

	FRotator TargetCameraOffsetRotation(0.0f, 0.0f, TargetCameraRoll + SmoothedStrafeRoll);
	if (bSliding)
	{
		TargetCameraOffsetRotation.Pitch = Tuning.SlideCameraPitch;
		TargetCameraOffsetRotation.Roll += Tuning.SlideCameraRoll;
	}
	CameraPunchRotation = FMath::RInterpTo(CameraPunchRotation, FRotator::ZeroRotator, DeltaSeconds, 14.0f);
	SmoothedCameraOffsetRotation = FMath::RInterpTo(
		SmoothedCameraOffsetRotation, TargetCameraOffsetRotation, DeltaSeconds, Tuning.CameraRollInterpSpeed);

	FRotator ShakeOffset = FRotator::ZeroRotator;
	if (CameraShakeRemaining > 0.0f && CameraShakeDuration > KINDA_SMALL_NUMBER)
	{
		CameraShakeRemaining = FMath::Max(0.0f, CameraShakeRemaining - DeltaSeconds);
		const float Envelope = CameraShakeRemaining / CameraShakeDuration;
		const float Mag = CameraShakeAmplitude * Envelope;
		const double Now = FPlatformTime::Seconds();
		ShakeOffset.Pitch = Mag * FMath::Sin(static_cast<float>(Now * 58.0));
		ShakeOffset.Yaw = Mag * 0.75f * FMath::Cos(static_cast<float>(Now * 47.0));
		ShakeOffset.Roll = Mag * 0.55f * FMath::Sin(static_cast<float>(Now * 73.0 + 1.1));
	}

	const FRotator LandingNodRot(-LandingPitchNod, 0.0f, 0.0f);
	FirstPersonCameraComponent->ClearAdditiveOffset();
	FirstPersonCameraComponent->AddAdditiveOffset(
      FTransform(SmoothedCameraOffsetRotation + CameraPunchRotation + ShakeOffset + LandingNodRot, FVector::ZeroVector), 0.0f);

	FVector TargetCameraLocation = CameraBaseRelativeLocation + HeadbobCameraOffset;
	TargetCameraLocation.Z -= LandingDipOffsetZ;
	const ACharacter* DefaultCharacter = GetClass() != nullptr ? GetClass()->GetDefaultObject<ACharacter>() : nullptr;
	const UCapsuleComponent* DefaultCapsule = DefaultCharacter != nullptr ? DefaultCharacter->GetCapsuleComponent() : nullptr;
	if (GetCapsuleComponent() != nullptr && DefaultCapsule != nullptr)
	{
		const float CurrentHalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
		const float HeightDrop = FMath::Max(0.0f,
			DefaultCapsule->GetUnscaledCapsuleHalfHeight() - CurrentHalfHeight);
		TargetCameraLocation.Z -= HeightDrop;

		if (BlankCapsuleMesh != nullptr)
		{
			const float CapsuleDiameterScale = (GetCapsuleComponent()->GetUnscaledCapsuleRadius() * 2.0f) / 100.0f;
			BlankCapsuleMesh->SetRelativeScale3D(FVector(
				CapsuleDiameterScale,
				CapsuleDiameterScale,
				FMath::Max(0.2f, (CurrentHalfHeight * 2.0f) / 100.0f)));
		}
	}
	FirstPersonCameraComponent->SetRelativeLocation(FMath::VInterpTo(
		FirstPersonCameraComponent->GetRelativeLocation(), TargetCameraLocation, DeltaSeconds, FMath::Max(16.0f, Tuning.CapsuleHeightInterpSpeed)));
}

void AAscensionCharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();
	HandleJumpExecuted(false, GetActorLocation());
}

void AAscensionCharacter::Landed(const FHitResult& Hit)
{
	const float ImpactSpeedZ = FMath::Abs(FMath::Min(0.0f, LastAirborneVelocityZ));
	LastAirborneVelocityZ = 0.0f;

	Super::Landed(Hit);

	const FParkourTuning& Tuning = ParkourComp != nullptr ? ParkourComp->GetTuning() : FParkourTuning();
	if (ImpactSpeedZ >= Tuning.MinLandingDipSpeedZ)
	{
		const float ExcessSpeed = ImpactSpeedZ - Tuning.MinLandingDipSpeedZ;
		float TargetDipZ = FMath::Clamp(3.6f + ExcessSpeed * Tuning.LandingDipScale, 3.6f, Tuning.MaxLandingDipZ);
		const float ImpactAlpha = FMath::Clamp(ExcessSpeed / 1450.0f, 0.0f, 1.0f);
		float TargetPitchNod = FMath::Lerp(1.5f, Tuning.MaxLandingPitchDeg, ImpactAlpha);

		// Smoothly blend into Slide without double-dipping when landing with Crouch/Slide held.
		const bool bLandingIntoSlide = ParkourComp != nullptr && (ParkourComp->IsSliding() || ParkourComp->IsCrouchOrSlideHeld());
		if (bLandingIntoSlide)
		{
			TargetDipZ *= 0.30f;
			TargetPitchNod *= 0.45f;
		}

		LandingDipOffsetZ = FMath::Max(LandingDipOffsetZ, TargetDipZ * 0.42f);
		LandingDipVelocityZ = FMath::Max(LandingDipVelocityZ, TargetDipZ * 9.5f);
		LandingPitchNod = FMath::Max(LandingPitchNod, TargetPitchNod);

		if (WeaponSwapComp != nullptr)
		{
			WeaponSwapComp->AddVelocityLagImpulse(FVector(0.0f, 0.0f, -FMath::Clamp(TargetDipZ * 0.24f, 1.0f, 4.8f)), -TargetPitchNod * 0.85f);
		}

		if (LandingSFX != nullptr)
		{
			const float Vol = FMath::Lerp(0.38f, 1.0f, ImpactAlpha);
			const float Pitch = FMath::Lerp(1.12f, 0.84f, ImpactAlpha);
			UGameplayStatics::PlaySoundAtLocation(this, LandingSFX.Get(), Hit.ImpactPoint, Vol, Pitch);
		}

		const FVector FeetLoc = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent() != nullptr ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.0f);
		if (ImpactSpeedZ >= 520.0f && GetWorld() != nullptr)
		{
			AAscensionStylizedFXActor::SpawnExpandingRing(
				GetWorld(),
				FeetLoc + FVector(0.0f, 0.0f, 4.0f),
				FRotator::ZeroRotator,
				FLinearColor(0.68f, 0.88f, 1.0f, 0.85f),
				18.0f,
				FMath::Lerp(68.0f, 165.0f, ImpactAlpha),
				3.5f,
				0.22f);
		}
		if (LandingBurstVFX != nullptr)
		{
			UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(
				this,
				LandingBurstVFX.Get(),
				FeetLoc,
				FRotator::ZeroRotator,
				FVector(FMath::Lerp(0.65f, 1.45f, ImpactAlpha)));
		}
	}
}

void AAscensionCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{	
	// Set up action bindings
  PlayerInputComponent->BindKey(EKeys::LeftControl, IE_Pressed, this, &AAscensionCharacter::SlideInputStarted);
	PlayerInputComponent->BindKey(EKeys::LeftControl, IE_Released, this, &AAscensionCharacter::SlideInputEnded);
	PlayerInputComponent->BindKey(EKeys::LeftShift, IE_Pressed, this, &AAscensionCharacter::SprintInputStarted);
	PlayerInputComponent->BindKey(EKeys::LeftShift, IE_Released, this, &AAscensionCharacter::SprintInputEnded);
	if (GrappleAction == nullptr)
	{
		PlayerInputComponent->BindKey(EKeys::ThumbMouseButton, IE_Pressed, this, &AAscensionCharacter::GrappleInputStarted);
		PlayerInputComponent->BindKey(EKeys::ThumbMouseButton, IE_Released, this, &AAscensionCharacter::GrappleInputEnded);
	}
	if (MeleeAction == nullptr)
	{
		PlayerInputComponent->BindKey(EKeys::V, IE_Pressed, this, &AAscensionCharacter::MeleeInputStarted);
		PlayerInputComponent->BindKey(EKeys::MiddleMouseButton, IE_Pressed, this, &AAscensionCharacter::MeleeInputStarted);
	}
	if (ReloadAction == nullptr)
	{
		PlayerInputComponent->BindKey(EKeys::R, IE_Pressed, this, &AAscensionCharacter::WeaponReloadStarted);
	}
	PlayerInputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AAscensionCharacter::SkipBossCinematicInput);
	PlayerInputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &AAscensionCharacter::SkipBossCinematicInput);

	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Jumping
        if (JumpAction != nullptr)
		{
			EnhancedInputComponent->BindAction(JumpAction.Get(), ETriggerEvent::Started, this, &AAscensionCharacter::DoJumpStart);
			EnhancedInputComponent->BindAction(JumpAction.Get(), ETriggerEvent::Completed, this, &AAscensionCharacter::DoJumpEnd);
		}

		// Moving
        if (MoveAction != nullptr)
		{
			EnhancedInputComponent->BindAction(MoveAction.Get(), ETriggerEvent::Triggered, this, &AAscensionCharacter::MoveInput);
		}

		if (SlideAction != nullptr)
		{
			EnhancedInputComponent->BindAction(SlideAction.Get(), ETriggerEvent::Started, this, &AAscensionCharacter::SlideInputStarted);
			EnhancedInputComponent->BindAction(SlideAction.Get(), ETriggerEvent::Completed, this, &AAscensionCharacter::SlideInputEnded);
			EnhancedInputComponent->BindAction(SlideAction.Get(), ETriggerEvent::Canceled, this, &AAscensionCharacter::SlideInputEnded);
		}

		if (GrappleAction != nullptr)
		{
			EnhancedInputComponent->BindAction(GrappleAction.Get(), ETriggerEvent::Started, this, &AAscensionCharacter::GrappleInputStarted);
			EnhancedInputComponent->BindAction(GrappleAction.Get(), ETriggerEvent::Completed, this, &AAscensionCharacter::GrappleInputEnded);
			EnhancedInputComponent->BindAction(GrappleAction.Get(), ETriggerEvent::Canceled, this, &AAscensionCharacter::GrappleInputEnded);
		}

		// Looking/Aiming
        if (LookAction != nullptr)
		{
			EnhancedInputComponent->BindAction(LookAction.Get(), ETriggerEvent::Triggered, this, &AAscensionCharacter::LookInput);
		}
		if (MouseLookAction != nullptr)
		{
			EnhancedInputComponent->BindAction(MouseLookAction.Get(), ETriggerEvent::Triggered, this, &AAscensionCharacter::LookInput);
		}

		if (WeaponFireAction != nullptr)
		{
			EnhancedInputComponent->BindAction(WeaponFireAction.Get(), ETriggerEvent::Started, this, &AAscensionCharacter::WeaponFireStarted);
			EnhancedInputComponent->BindAction(WeaponFireAction.Get(), ETriggerEvent::Completed, this, &AAscensionCharacter::WeaponFireEnded);
			EnhancedInputComponent->BindAction(WeaponFireAction.Get(), ETriggerEvent::Canceled, this, &AAscensionCharacter::WeaponFireEnded);
		}

		if (ReloadAction != nullptr)
		{
			EnhancedInputComponent->BindAction(ReloadAction.Get(), ETriggerEvent::Started, this, &AAscensionCharacter::WeaponReloadStarted);
		}

		if (InteractAction != nullptr)
		{
			EnhancedInputComponent->BindAction(InteractAction.Get(), ETriggerEvent::Started, this, &AAscensionCharacter::WeaponInteractStarted);
		}

		if (ThrowWeaponAction != nullptr)
		{
			EnhancedInputComponent->BindAction(ThrowWeaponAction.Get(), ETriggerEvent::Started, this, &AAscensionCharacter::WeaponThrowStarted);
		}

		if (MeleeAction != nullptr)
		{
			EnhancedInputComponent->BindAction(MeleeAction.Get(), ETriggerEvent::Started, this, &AAscensionCharacter::MeleeInputStarted);
		}
	}
	else
	{
		UE_LOG(LogAscension, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}


void AAscensionCharacter::MoveInput(const FInputActionValue& Value)
{
	// get the Vector2D move axis
	FVector2D MovementVector = Value.Get<FVector2D>();

	// pass the axis values to the move input
	DoMove(MovementVector.X, MovementVector.Y);

}

void AAscensionCharacter::LookInput(const FInputActionValue& Value)
{
	// get the Vector2D look axis
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// pass the axis values to the aim input
	DoAim(LookAxisVector.X, LookAxisVector.Y);

}

void AAscensionCharacter::DoAim(float Yaw, float Pitch)
{
	if (!bIsDead && !bInBossCinematic && GetController())
	{
		// pass the rotation inputs
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
		if (WeaponSwapComp != nullptr)
		{
			WeaponSwapComp->AddLookInput(Yaw, Pitch);
		}
	}
}

void AAscensionCharacter::DoMove(float Right, float Forward)
{
	if (!bIsDead && !bInBossCinematic && GetController())
	{
		// pass the move inputs
		AddMovementInput(GetActorRightVector(), Right);
		AddMovementInput(GetActorForwardVector(), Forward);
	}
}

void AAscensionCharacter::DoJumpStart()
{
	if (bInBossCinematic)
	{
		SkipBossCinematicInput();
		return;
	}
	if (bIsDead)
	{
		return;
	}
   if (ParkourComp != nullptr && ParkourComp->HandleJumpPressed())
	{
		return;
	}
	// pass Jump to the character
	Jump();
}

void AAscensionCharacter::DoJumpEnd()
{
	// pass StopJumping to the character
	StopJumping();
}

void AAscensionCharacter::SlideInputStarted()
{
	if (!bIsDead && !bInBossCinematic && ParkourComp != nullptr)
	{
		ParkourComp->SetSlideInput(true);
	}
}

void AAscensionCharacter::SlideInputEnded()
{
	if (ParkourComp != nullptr)
	{
		ParkourComp->SetSlideInput(false);
	}
}

void AAscensionCharacter::SprintInputStarted()
{
	if (!bIsDead && !bInBossCinematic && ParkourComp != nullptr)
	{
		ParkourComp->SetSprintInput(true);
	}
}

void AAscensionCharacter::SprintInputEnded()
{
	if (ParkourComp != nullptr)
	{
		ParkourComp->SetSprintInput(false);
	}
}

void AAscensionCharacter::GrappleInputStarted()
{
	if (!bIsDead && !bInBossCinematic && ParkourComp != nullptr)
	{
		ParkourComp->FireGrappleHook();
	}
}

void AAscensionCharacter::GrappleInputEnded()
{
	if (ParkourComp != nullptr)
	{
		ParkourComp->ReleaseGrappleHook();
	}
}

void AAscensionCharacter::WeaponFireStarted()
{
	if (!bIsDead && !bInBossCinematic && WeaponSwapComp != nullptr)
	{
		WeaponSwapComp->HandleFirePressed();
	}
}

void AAscensionCharacter::WeaponFireEnded()
{
	if (WeaponSwapComp != nullptr)
	{
		WeaponSwapComp->HandleFireReleased();
	}
}

void AAscensionCharacter::WeaponReloadStarted()
{
	if (bInBossCinematic)
	{
		return;
	}
	bool bCanTriggerReplay = bIsDead;
	if (!bCanTriggerReplay)
	{
		if (const APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (const AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
			{
				bCanTriggerReplay = HUD->IsDemoComplete();
			}
		}
	}
	if (bCanTriggerReplay)
	{
		RespawnAtCheckpoint();
		return;
	}
	if (WeaponSwapComp != nullptr)
	{
		WeaponSwapComp->HandleReloadPressed();
	}
}

void AAscensionCharacter::WeaponInteractStarted()
{
	if (!bIsDead && !bInBossCinematic && WeaponSwapComp != nullptr)
	{
		WeaponSwapComp->HandleInteractPressed();
	}
}

void AAscensionCharacter::WeaponThrowStarted()
{
	if (!bIsDead && !bInBossCinematic && WeaponSwapComp != nullptr)
	{
		WeaponSwapComp->HandleThrowPressed();
	}
}

float AAscensionCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	UWorld* World = GetWorld();
	if (bIsDead || bGodMode || DamageAmount <= 0.0f || World == nullptr)
	{
		return 0.0f;
	}

	const double Now = World->GetTimeSeconds();
	if (Now < DamageInvulnerabilityEndTime)
	{
		return 0.0f;
	}

	const float AppliedDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (AppliedDamage <= 0.0f)
	{
		return 0.0f;
	}

	DamageInvulnerabilityEndTime = Now + static_cast<double>(DamageInvulnerabilityDuration);
	CurrentHealth = FMath::Clamp(CurrentHealth - AppliedDamage, 0.0f, MaxHealth);

	if (PlayerHitSFX != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, PlayerHitSFX.Get(), 0.78f, FMath::RandRange(0.95f, 1.05f));
	}

	const float RollDirection = FMath::RandBool() ? 1.0f : -1.0f;
	CameraPunchRotation = FRotator(-3.5f, FMath::RandRange(-1.8f, 1.8f), RollDirection * 5.0f);

	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
		{
			HUD->TriggerDamageFlash(FMath::Clamp(AppliedDamage / 35.0f, 0.35f, 1.0f));
		}
	}

	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);
	OnPlayerDamaged.Broadcast(AppliedDamage, DamageCauser);

	if (CurrentHealth <= 0.0f)
	{
		HandlePlayerDeath();
	}

	return AppliedDamage;
}

void AAscensionCharacter::SetCheckpointTransform(const FTransform& NewTransform)
{
	LastCheckpointTransform = NewTransform;
}

void AAscensionCharacter::HandlePlayerDeath()
{
	if (bIsDead)
	{
		return;
	}

	bIsDead = true;
	++DeathsCount;
	ClearHitstop();
	StopLoopingMovementAudio();
	bIsKatanaSlashing = false;
	if (KatanaMesh != nullptr)
	{
		KatanaMesh->SetVisibility(false);
	}
	SetBossCinematicState(false, nullptr);
	CameraShakeRemaining = 0.0f;
	CameraShakeAmplitude = 0.0f;
	FOVImpulseOffset = 0.0f;

	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
		{
			HUD->SetCinematicRevealMode(false);
		}
	}

	if (ParkourComp != nullptr)
	{
		ParkourComp->ReleaseGrappleHook();
		ParkourComp->StopMovementImmediately();
		ParkourComp->SetSprintInput(false);
		ParkourComp->SetSlideInput(false);
	}
	if (WeaponSwapComp != nullptr)
	{
		WeaponSwapComp->CancelActiveActionsForDeath();
	}

	OnPlayerDied.Broadcast();

	if (UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this))
	{
		Cloud->NotifyPlayerDied(TEXT("CombatOrHazard"));
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RespawnTimerHandle);
		World->GetTimerManager().SetTimer(
			RespawnTimerHandle,
			this,
			&AAscensionCharacter::RespawnAtCheckpoint,
			FMath::Max(0.1f, RespawnDelay),
			false);
	}
}

void AAscensionCharacter::RespawnAtCheckpoint()
{
	UWorld* World = GetWorld();
	if (World != nullptr)
	{
		World->GetTimerManager().ClearTimer(RespawnTimerHandle);
	}

	ClearHitstop();
	StopLoopingMovementAudio();
	bIsKatanaSlashing = false;
	if (KatanaMesh != nullptr)
	{
		KatanaMesh->SetVisibility(false);
	}
	SetBossCinematicState(false, nullptr);
	bIsDead = false;
	CurrentHealth = MaxHealth;
	NextAllowedMeleeTime = -100.0;
	DamageInvulnerabilityEndTime = World != nullptr ? World->GetTimeSeconds() + 0.35 : 0.0;
	CameraPunchRotation = FRotator::ZeroRotator;
	TargetCameraRoll = 0.0f;
	SmoothedStrafeRoll = 0.0f;
	LandingDipOffsetZ = 0.0f;
	LandingDipVelocityZ = 0.0f;
	LandingPitchNod = 0.0f;
	LastAirborneVelocityZ = 0.0f;
	SmoothedCameraOffsetRotation = FRotator::ZeroRotator;
	CameraShakeRemaining = 0.0f;
	CameraShakeAmplitude = 0.0f;
	FOVImpulseOffset = 0.0f;

	if (ParkourComp != nullptr)
	{
		ParkourComp->ResetForRespawn();
	}
	if (WeaponSwapComp != nullptr)
	{
		WeaponSwapComp->CancelActiveActionsForDeath();
	}

	const FVector RespawnLoc = LastCheckpointTransform.GetLocation();
	const FRotator RespawnRot(0.0f, LastCheckpointTransform.Rotator().Yaw, 0.0f);
	SetActorLocationAndRotation(RespawnLoc, RespawnRot, false, nullptr, ETeleportType::TeleportPhysics);

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetControlRotation(RespawnRot);
		if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
		{
			const bool bWasDemoComplete = HUD->IsDemoComplete();
			HUD->SetCinematicRevealMode(false);
			HUD->SetDemoComplete(false);
			if (bWasDemoComplete)
			{
				ResetRunStats();
				if (UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this))
				{
					Cloud->StartNewRun(true);
				}
			}
		}
	}

	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);
	OnPlayerRespawned.Broadcast();
}

void AAscensionCharacter::SetBossCinematicState(bool bActive, AActor* FocusTarget)
{
	bInBossCinematic = bActive;
	CinematicFocusActor = bActive ? FocusTarget : nullptr;
	if (bActive)
	{
		if (ParkourComp != nullptr)
		{
			ParkourComp->ReleaseGrappleHook();
			ParkourComp->SetSprintInput(false);
			ParkourComp->SetSlideInput(false);
		}
		if (WeaponSwapComp != nullptr)
		{
			WeaponSwapComp->HandleFireReleased();
		}
	}
}

void AAscensionCharacter::TriggerCameraShake(float AmplitudeDeg, float DurationSeconds)
{
	if (DurationSeconds <= KINDA_SMALL_NUMBER || AmplitudeDeg <= KINDA_SMALL_NUMBER)
	{
		return;
	}
	if (CameraShakeRemaining <= KINDA_SMALL_NUMBER || AmplitudeDeg >= CameraShakeAmplitude)
	{
		CameraShakeAmplitude = AmplitudeDeg;
		CameraShakeDuration = DurationSeconds;
		CameraShakeRemaining = DurationSeconds;
	}
	else
	{
		CameraShakeRemaining = FMath::Max(CameraShakeRemaining, DurationSeconds);
	}
}

void AAscensionCharacter::TriggerFOVImpulse(float DeltaFOV)
{
	FOVImpulseOffset = FMath::Clamp(FOVImpulseOffset + DeltaFOV, -10.0f, 12.0f);
}

void AAscensionCharacter::SkipBossCinematicInput()
{
	if (!bInBossCinematic)
	{
		return;
	}
	if (AAscensionBossBase* Boss = Cast<AAscensionBossBase>(CinematicFocusActor.Get()))
	{
		Boss->SkipIntroReveal();
	}
}

void AAscensionCharacter::ToggleGodMode()
{
	bGodMode = !bGodMode;
	if (GEngine != nullptr)
	{
		GEngine->AddOnScreenDebugMessage(
			static_cast<uint64>(GetUniqueID()) + 205,
			2.0f,
			bGodMode ? FColor::Green : FColor::Silver,
			FString::Printf(TEXT("GodMode: %s"), bGodMode ? TEXT("ON") : TEXT("OFF")));
	}
}

void AAscensionCharacter::MeleeInputStarted()
{
	UWorld* World = GetWorld();
	if (bIsDead || bInBossCinematic || ParkourComp == nullptr || World == nullptr)
	{
		return;
	}

	const double Now = World->GetTimeSeconds();
	if (Now < NextAllowedMeleeTime)
	{
		return;
	}

	const FParkourTuning& Tuning = ParkourComp->GetTuning();
	NextAllowedMeleeTime = Now + static_cast<double>(Tuning.MeleeCooldown);

	// Alternate diagonal katana combo slashes: Upper-Right -> Lower-Left, then Upper-Left -> Lower-Right.
	bCurrentKatanaSlashLeftToRight = bNextKatanaSlashLeftToRight;
	bNextKatanaSlashLeftToRight = !bNextKatanaSlashLeftToRight;
	bIsKatanaSlashing = true;
	KatanaSlashElapsed = 0.0f;
	if (KatanaMesh != nullptr)
	{
		if (KatanaStaticMesh != nullptr && KatanaMesh->GetStaticMesh() != KatanaStaticMesh.Get())
		{
			KatanaMesh->SetStaticMesh(KatanaStaticMesh.Get());
			KatanaMesh->SetRelativeScale3D(FVector::OneVector);
		}
		KatanaMesh->SetVisibility(true);
	}

	if (MeleeWhooshSFX != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, MeleeWhooshSFX.Get(), 0.72f, FMath::RandRange(0.95f, 1.09f));
	}

	const float SlashSign = bCurrentKatanaSlashLeftToRight ? 1.0f : -1.0f;
	CameraPunchRotation = FRotator(-2.6f, SlashSign * 2.8f, -SlashSign * 3.2f);
	if (WeaponSwapComp != nullptr)
	{
		// Smoothly dip any held gun out of view during the katana slash WITHOUT cancelling active reload.
		WeaponSwapComp->TriggerKatanaHolsterDip(KatanaSlashDuration);
	}

	FVector ViewLocation = GetActorLocation();
	FRotator ViewRotation = GetActorRotation();
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
	}
	else if (FirstPersonCameraComponent != nullptr)
	{
		ViewLocation = FirstPersonCameraComponent->GetComponentLocation();
		ViewRotation = FirstPersonCameraComponent->GetComponentRotation();
	}

	const FVector AimForward = ViewRotation.Vector();
	const FVector TraceEnd = ViewLocation + AimForward * Tuning.MeleeRange;

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(AscensionMeleeSweep), false, this);
	QueryParams.AddIgnoredActor(this);
	if (WeaponSwapComp != nullptr && WeaponSwapComp->GetCurrentWeapon() != nullptr)
	{
		QueryParams.AddIgnoredActor(WeaponSwapComp->GetCurrentWeapon());
	}

	FHitResult Hit;
	bool bHit = World->LineTraceSingleByChannel(Hit, ViewLocation, TraceEnd, ECC_Visibility, QueryParams);
	const bool bDirectCombatHit = bHit && Hit.GetActor() != nullptr
		&& Hit.GetActor()->FindComponentByClass<UCombatTargetComponent>() != nullptr;

	if (!bDirectCombatHit)
	{
		FHitResult SweepHit;
		const bool bSweepHit = World->SweepSingleByChannel(
			SweepHit,
			ViewLocation,
			TraceEnd,
			FQuat::Identity,
			ECC_Visibility,
			FCollisionShape::MakeSphere(Tuning.MeleeRadius),
			QueryParams);
		if (bSweepHit && SweepHit.GetActor() != nullptr)
		{
			if (!bHit || SweepHit.GetActor()->FindComponentByClass<UCombatTargetComponent>() != nullptr)
			{
				Hit = SweepHit;
				bHit = true;
			}
		}
	}

	const FRotator SlashPlaneRot = (ViewRotation + FRotator(0.0f, 0.0f, bCurrentKatanaSlashLeftToRight ? -34.0f : 34.0f));
	const FVector SlashArcCenter = ViewLocation + AimForward * 64.0f + FVector(0.0f, 0.0f, -6.0f);

	if (!bHit || Hit.GetActor() == nullptr)
	{
		AAscensionStylizedFXActor::SpawnKatanaSlashArc(
			World,
			SlashArcCenter,
			SlashPlaneRot,
			bCurrentKatanaSlashLeftToRight,
			FLinearColor(0.16f, 0.94f, 1.0f, 1.0f),
			78.0f,
			0.17f);
		if (KatanaSlashVFX != nullptr)
		{
			UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, KatanaSlashVFX.Get(), SlashArcCenter, SlashPlaneRot);
		}
		return;
	}

	AActor* HitActor = Hit.GetActor();
	UCombatTargetComponent* CombatTarget = HitActor->FindComponentByClass<UCombatTargetComponent>();

	const bool bGrappleChainEligible = ParkourComp->IsGrappling()
		|| ParkourComp->IsGrappleExtending()
		|| ParkourComp->IsFalling()
		|| ParkourComp->IsWithinPostGrappleGrace();
	const bool bSupportsMeleeBounce = (CombatTarget != nullptr && CombatTarget->bGrantsMeleeBounce && bGrappleChainEligible);
	const bool bBounceSuppressedByCrouch = bSupportsMeleeBounce
		&& Tuning.bSuppressMeleeBounceWhenCrouching
		&& ParkourComp->IsCrouchOrSlideHeld();
	const bool bWillBounce = bSupportsMeleeBounce && !bBounceSuppressedByCrouch;

	float DamageMultiplier = 1.0f;
	ECombatHitResult HitResult = ECombatHitResult::Normal;
	if (CombatTarget != nullptr)
	{
		HitResult = CombatTarget->EvaluateHit(Hit, DamageMultiplier);
	}

	float FinalDamage = Tuning.BaseMeleeDamage * DamageMultiplier;
	if (bSupportsMeleeBounce)
	{
		const float BounceBase = FMath::Max(Tuning.GrappleMeleeDamage, Tuning.BaseMeleeDamage);
		FinalDamage = (HitResult == ECombatHitResult::Normal) ? BounceBase : (BounceBase * DamageMultiplier);
	}

	const float AppliedDamage = UGameplayStatics::ApplyPointDamage(
		HitActor,
		FinalDamage,
		AimForward,
		Hit,
		GetController(),
		this,
		UDamageType::StaticClass());

	if (UPrimitiveComponent* HitComp = Hit.GetComponent())
	{
		if (HitComp->IsSimulatingPhysics())
		{
			HitComp->AddImpulseAtLocation(AimForward * 28000.0f, Hit.ImpactPoint, Hit.BoneName);
		}
	}

	const bool bFlareSlash = bWillBounce || (HitResult == ECombatHitResult::WeakPointCrit);
	const FLinearColor ArcColor = bFlareSlash
		? FLinearColor(1.0f, 0.80f, 0.22f, 1.0f)
		: FLinearColor(0.16f, 0.94f, 1.0f, 1.0f);
	AAscensionStylizedFXActor::SpawnKatanaSlashArc(
		World,
		SlashArcCenter,
		SlashPlaneRot,
		bCurrentKatanaSlashLeftToRight,
		ArcColor,
		bFlareSlash ? 96.0f : 80.0f,
		bFlareSlash ? 0.22f : 0.17f);
	if (KatanaSlashVFX != nullptr)
	{
		UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(
			this,
			KatanaSlashVFX.Get(),
			SlashArcCenter,
			SlashPlaneRot,
			FVector(bFlareSlash ? 1.35f : 1.0f));
	}
	if (KatanaHitSparksVFX != nullptr)
	{
		UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, KatanaHitSparksVFX.Get(), Hit.ImpactPoint, Hit.ImpactNormal.Rotation());
	}

	const bool bCombatDamageApplied = (AppliedDamage > 0.0f)
		&& ((CombatTarget != nullptr) || HitActor->IsA<APawn>());
	if (bCombatDamageApplied)
	{
		if (HitResult == ECombatHitResult::WeakPointCrit)
		{
			RecordWeakPointCrit();
		}
		if (MeleeImpactSFX != nullptr)
		{
			UGameplayStatics::PlaySoundAtLocation(this, MeleeImpactSFX.Get(), Hit.ImpactPoint, 0.88f, FMath::RandRange(0.94f, 1.08f));
		}

		const bool bTargetKilled = (CombatTarget != nullptr && CombatTarget->IsTargetDead())
			|| !IsValid(HitActor)
			|| HitActor->IsActorBeingDestroyed()
			|| HitActor->ActorHasTag(FName(TEXT("Dead")));
		if (const APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
			{
				HUD->TriggerHitmarker(HitResult, bTargetKilled);
			}
		}
	}

	if (bWillBounce)
	{
		ParkourComp->LaunchFromMeleeBounce(Tuning.MeleeBounceUpwardBoost, Tuning.MeleeBounceForwardBoost);
		AAscensionStylizedFXActor::SpawnExpandingRing(
			World,
			Hit.ImpactPoint,
			FRotator::ZeroRotator,
			FLinearColor(1.0f, 0.78f, 0.18f, 1.0f),
			24.0f,
			195.0f,
			8.0f,
			0.28f);
		if (KatanaBounceBurstVFX != nullptr)
		{
			UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, KatanaBounceBurstVFX.Get(), Hit.ImpactPoint);
		}
		if (KatanaBounceSFX != nullptr)
		{
			UGameplayStatics::PlaySound2D(this, KatanaBounceSFX.Get(), 0.92f, FMath::RandRange(0.98f, 1.06f));
		}
		TriggerHitstop(Tuning.MeleeHitstopDuration);
		TriggerCameraShake(1.45f, 0.25f);
		TriggerFOVImpulse(5.8f);
	}
	else if (bBounceSuppressedByCrouch && (ParkourComp->IsGrappling() || ParkourComp->IsGrappleExtending()))
	{
		ParkourComp->ReleaseGrappleHook();
	}
}

void AAscensionCharacter::TriggerHitstop(float DurationSeconds)
{
	UWorld* World = GetWorld();
	if (DurationSeconds <= KINDA_SMALL_NUMBER || World == nullptr)
	{
		return;
	}

	HitstopEndRealTime = FPlatformTime::Seconds() + static_cast<double>(DurationSeconds);
	UGameplayStatics::SetGlobalTimeDilation(World, 0.05f);

	if (!HitstopTickerHandle.IsValid())
	{
		HitstopTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
			FTickerDelegate::CreateWeakLambda(this, [this](float) -> bool
			{
				if (GetWorld() == nullptr || FPlatformTime::Seconds() >= HitstopEndRealTime)
				{
					ClearHitstop();
					return false;
				}
				return true;
			}));
	}
}

void AAscensionCharacter::ClearHitstop()
{
	if (HitstopTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(HitstopTickerHandle);
		HitstopTickerHandle.Reset();
	}
	HitstopEndRealTime = 0.0;

	if (UWorld* World = GetWorld())
	{
		if (World->GetWorldSettings() != nullptr)
		{
			UGameplayStatics::SetGlobalTimeDilation(World, 1.0f);
		}
	}
}

void AAscensionCharacter::UpdateGrappleRopeVisual()
{
	if (GrappleRopeMesh == nullptr || GrappleRopeMesh->GetInstanceCount() <= 0)
	{
		return;
	}

	const bool bExtending = ParkourComp != nullptr && ParkourComp->IsGrappleExtending();
	const bool bGrappling = ParkourComp != nullptr && ParkourComp->IsGrappling();
	auto HideRopeVisuals = [this]()
	{
		if (GrappleRopeMesh->IsVisible())
		{
			GrappleRopeMesh->SetVisibility(false);
		}
	};
	if (!bExtending && !bGrappling)
	{
		HideRopeVisuals();
		return;
	}

	FVector ViewLocation = GetActorLocation();
	FRotator ViewRotation = GetActorRotation();
	if (const APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
	}
	else if (FirstPersonCameraComponent != nullptr)
	{
		ViewLocation = FirstPersonCameraComponent->GetComponentLocation();
		ViewRotation = FirstPersonCameraComponent->GetComponentRotation();
	}

	const FVector RopeStart = ViewLocation + ViewRotation.RotateVector(FVector(24.0f, 14.0f, -14.0f));
	const FVector RopeTarget = ParkourComp->GetGrappleTarget();
	const float ExtendAlpha = ParkourComp->GetGrappleExtendAlpha();
	const FVector CurrentEnd = FMath::Lerp(RopeStart, RopeTarget, ExtendAlpha);
	const FVector ToTip = CurrentEnd - RopeStart;
	const float Distance = ToTip.Size();
	if (Distance <= 1.0f)
	{
		HideRopeVisuals();
		return;
	}

	const FVector RopeDir = ToTip / Distance;
	const FVector CameraUp = ViewRotation.RotateVector(FVector::UpVector);
	const FVector UpRef = FMath::Abs(FVector::DotProduct(RopeDir, CameraUp)) > 0.98f
		? ViewRotation.RotateVector(FVector::ForwardVector)
		: CameraUp;
	const FVector SideAxis = FVector::CrossProduct(UpRef, RopeDir).GetSafeNormal();
	const FVector UpAxis = FVector::CrossProduct(RopeDir, SideAxis).GetSafeNormal();

	const float TimeSinceConnect = ParkourComp->GetTimeSinceGrappleConnected();
	const float ConnectDecay = bGrappling ? FMath::Exp(-TimeSinceConnect * 6.0f) : 0.0f;
	const float WorldTime = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : 0.0f;
	const float EnergyPulse = 1.0f + 0.14f * FMath::Sin(WorldTime * 20.0f);

	if (GrappleRopeMID != nullptr)
	{
		GrappleRopeMID->SetScalarParameterValue(TEXT("ConnectFlash"), ConnectDecay);
		GrappleRopeMID->SetScalarParameterValue(TEXT("ExtendAlpha"), ExtendAlpha);
		GrappleRopeMID->SetScalarParameterValue(TEXT("GlowIntensity"), (10.5f + 7.5f * ConnectDecay) * EnergyPulse);
	}

	const int32 SegmentCount = GrappleRopeMesh->GetInstanceCount();
	TArray<FVector> Points;
	Points.SetNumUninitialized(SegmentCount + 1);
	for (int32 i = 0; i <= SegmentCount; ++i)
	{
		const float U = static_cast<float>(i) / static_cast<float>(SegmentCount);
		FVector Offset = FVector::ZeroVector;

		// Strict cast-only whip: wiggle ONLY while extending (ExtendAlpha < 1.0f);
		// the exact instant it latches (ExtendAlpha >= 1.0f), wiggle amplitude is 0.0f (100% rigid taut line).
		if (bExtending && ExtendAlpha < 1.0f)
		{
			const float PinWeight = FMath::Sin(PI * U);
			const float CastEnvelope = FMath::Sin(PI * ExtendAlpha);
			const float CastWaveSide = FMath::Sin(U * PI * 3.5f - ExtendAlpha * 18.0f) * CastEnvelope;
			const float CastWaveUp = FMath::Cos(U * PI * 2.5f - ExtendAlpha * 14.0f) * CastEnvelope;
			Offset = SideAxis * (CastWaveSide * 11.5f * PinWeight) + UpAxis * (CastWaveUp * 5.5f * PinWeight);
		}

		Points[i] = FMath::Lerp(RopeStart, CurrentEnd, U) + Offset;
	}

	TArray<FTransform> SegmentTransforms;
	SegmentTransforms.Reserve(SegmentCount);
	for (int32 i = 0; i < SegmentCount; ++i)
	{
		const FVector SegDelta = Points[i + 1] - Points[i];
		const float SegLen = FMath::Max(0.1f, SegDelta.Size());
		const FVector SegDir = SegDelta / SegLen;
		const FVector SegUpHint = FMath::Abs(FVector::DotProduct(SegDir, UpAxis)) > 0.98f ? SideAxis : UpAxis;
		const FQuat SegRot = FRotationMatrix::MakeFromXZ(SegDir, SegUpHint).ToQuat();
		const FVector SegMid = (Points[i] + Points[i + 1]) * 0.5f;
		SegmentTransforms.Emplace(SegRot, SegMid, FVector(SegLen / 100.0f, 0.055f, 0.018f));
	}

	GrappleRopeMesh->SetVisibility(true);
	GrappleRopeMesh->BatchUpdateInstancesTransforms(0, SegmentTransforms, true, true, true);
}

bool AAscensionCharacter::IsWallRunning() const
{
	return ParkourComp != nullptr && ParkourComp->IsWallRunning();
}

bool AAscensionCharacter::IsSliding() const
{
	return ParkourComp != nullptr && ParkourComp->IsSliding();
}

bool AAscensionCharacter::IsWallClimbing() const
{
	return ParkourComp != nullptr && ParkourComp->IsWallClimbing();
}

bool AAscensionCharacter::IsGrappling() const
{
	return ParkourComp != nullptr && ParkourComp->IsGrappling();
}

float AAscensionCharacter::GetCurrentSpeed2D() const
{
	return ParkourComp != nullptr ? ParkourComp->GetCurrentSpeed2D() : GetVelocity().Size2D();
}

FString AAscensionCharacter::GetMovementStateDebugString() const
{
	return ParkourComp != nullptr ? ParkourComp->GetMovementStateDebugString() : TEXT("Parkour movement component unavailable");
}

void AAscensionCharacter::HandleWallRunStarted(EWallRunSide Side)
{
	ApplyCameraRollTilt(Side);
}

void AAscensionCharacter::HandleWallRunEnded()
{
	ClearCameraRollTilt();
}

void AAscensionCharacter::HandleGrappleStarted(FVector Target)
{
	if (GrappleConnectSFX != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, GrappleConnectSFX.Get(), 0.90f, FMath::RandRange(0.96f, 1.05f));
	}
	if (ParkourComp != nullptr)
	{
		TriggerFOVImpulse(ParkourComp->GetTuning().GrappleLatchFOVKick);
	}
	TriggerCameraShake(0.65f, 0.14f);

	if (UWorld* World = GetWorld())
	{
		const FVector ViewDir = (Target - GetActorLocation()).GetSafeNormal();
		const FRotator LatchPlaneRot = (ViewDir.Rotation() + FRotator(90.0f, 0.0f, 0.0f));
		AAscensionStylizedFXActor::SpawnExpandingRing(
			World,
			Target,
			LatchPlaneRot,
			FLinearColor(1.0f, 0.56f, 0.12f, 1.0f),
			14.0f,
			98.0f,
			5.0f,
			0.22f);
	}
	if (GrappleLatchVFX != nullptr)
	{
		UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, GrappleLatchVFX.Get(), Target);
	}
}

void AAscensionCharacter::HandleGrappleEnded()
{
	if (GrappleReleaseSFX != nullptr && !bIsDead)
	{
		UGameplayStatics::PlaySound2D(this, GrappleReleaseSFX.Get(), 0.45f, FMath::RandRange(0.98f, 1.08f));
	}
}

void AAscensionCharacter::HandleGrappleCast(FVector StartLocation, FVector TargetLocation)
{
	if (GrappleCastSFX != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, GrappleCastSFX.Get(), 0.72f, FMath::RandRange(0.97f, 1.06f));
	}
	if (GrappleCastVFX != nullptr && FirstPersonCameraComponent != nullptr)
	{
		const FRotator CamRot = FirstPersonCameraComponent->GetComponentRotation();
		const FVector HandOrigin = FirstPersonCameraComponent->GetComponentLocation() + CamRot.RotateVector(FVector(28.0f, 14.0f, -14.0f));
		UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, GrappleCastVFX.Get(), HandOrigin, (TargetLocation - HandOrigin).Rotation());
	}
}

void AAscensionCharacter::HandleJumpExecuted(bool bIsAirJump, FVector JumpLocation)
{
	const FParkourTuning& Tuning = ParkourComp != nullptr ? ParkourComp->GetTuning() : FParkourTuning();
	TriggerFOVImpulse(bIsAirJump ? Tuning.AirJumpFOVKick : Tuning.JumpFOVKick);

	if (WeaponSwapComp != nullptr)
	{
		WeaponSwapComp->AddVelocityLagImpulse(FVector(0.0f, 0.0f, -2.6f), -2.0f);
	}

	USoundBase* ChosenJumpSFX = (bIsAirJump && DoubleJumpSFX != nullptr) ? DoubleJumpSFX.Get() : JumpSFX.Get();
	if (ChosenJumpSFX != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, ChosenJumpSFX, bIsAirJump ? 0.72f : 0.56f, FMath::RandRange(0.96f, 1.06f));
	}

	const FVector FeetLoc = JumpLocation - FVector(0.0f, 0.0f, GetCapsuleComponent() != nullptr ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.0f);
	if (GetWorld() != nullptr)
	{
		AAscensionStylizedFXActor::SpawnExpandingRing(
			GetWorld(),
			FeetLoc + FVector(0.0f, 0.0f, 6.0f),
			FRotator::ZeroRotator,
			bIsAirJump ? FLinearColor(0.18f, 0.94f, 1.0f, 0.95f) : FLinearColor(0.75f, 0.92f, 1.0f, 0.70f),
			18.0f,
			bIsAirJump ? 128.0f : 86.0f,
			bIsAirJump ? 4.5f : 3.0f,
			0.22f);
	}
	if (JumpRingVFX != nullptr)
	{
		UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(
			this,
			JumpRingVFX.Get(),
			FeetLoc,
			FRotator::ZeroRotator,
			FVector(bIsAirJump ? 1.15f : 0.78f));
	}
}

void AAscensionCharacter::HandleSlideStarted(FVector SlideLocation, float EntrySpeed)
{
	if (ParkourComp != nullptr)
	{
		TriggerFOVImpulse(ParkourComp->GetTuning().SlideFOVKick);
	}
	if (SlideSparksVFX != nullptr)
	{
		const FVector FeetLoc = SlideLocation - FVector(0.0f, 0.0f, 48.0f);
		UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, SlideSparksVFX.Get(), FeetLoc, (-GetVelocity()).Rotation());
	}
}

void AAscensionCharacter::HandleSlideEnded()
{
	SlideVFXAccum = 0.0f;
}

void AAscensionCharacter::HandleLedgeMantled(FVector LedgeLocation)
{
	TriggerFOVImpulse(2.6f);
	CameraPunchRotation += FRotator(-2.2f, 0.0f, 1.4f);
	if (LedgeMantleSFX != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, LedgeMantleSFX.Get(), 0.68f, FMath::RandRange(0.96f, 1.06f));
	}
	if (FootstepDustVFX != nullptr)
	{
		UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, FootstepDustVFX.Get(), LedgeLocation, FRotator::ZeroRotator, FVector(0.9f));
	}
}

void AAscensionCharacter::UpdateKatanaSlashAnimation(float DeltaSeconds)
{
	if (KatanaPivot == nullptr || KatanaMesh == nullptr)
	{
		return;
	}

	if (!bIsKatanaSlashing)
	{
		if (KatanaMesh->IsVisible())
		{
			KatanaMesh->SetVisibility(false);
		}
		return;
	}

	KatanaSlashElapsed += DeltaSeconds;
	const float Duration = FMath::Max(0.15f, KatanaSlashDuration);
	if (KatanaSlashElapsed >= Duration)
	{
		bIsKatanaSlashing = false;
		KatanaMesh->SetVisibility(false);
		return;
	}

	const float T = FMath::Clamp(KatanaSlashElapsed / Duration, 0.0f, 1.0f);
	const float Side = bCurrentKatanaSlashLeftToRight ? -1.0f : 1.0f;

	// Diagonal arc from upper outer corner -> center impact -> opposite lower corner -> tucked holster
	const FVector StartPos(30.0f, Side * 34.0f, 22.0f);
	const FVector MidPos(48.0f, -Side * 4.0f, -3.0f);
	const FVector EndPos(34.0f, -Side * 38.0f, -24.0f);
	const FVector HolsterPos(18.0f, -Side * 26.0f, -38.0f);

	const FRotator StartRot(38.0f, -Side * 58.0f, Side * 48.0f);
	const FRotator MidRot(-8.0f, Side * 6.0f, Side * 34.0f);
	const FRotator EndRot(-44.0f, Side * 66.0f, Side * 22.0f);
	const FRotator HolsterRot(-68.0f, Side * 45.0f, Side * 55.0f);

	FVector LocalPos = MidPos;
	FRotator LocalRot = MidRot;

	if (T < 0.34f)
	{
		// Fast snappy ease-out diagonal draw & strike across screen
		const float StrikeAlpha = FMath::InterpEaseOut(0.0f, 1.0f, T / 0.34f, 2.8f);
		LocalPos = FMath::Lerp(StartPos, EndPos, StrikeAlpha);
		// Push slightly forward mid-arc so the curved blade fills the center cleanly
		LocalPos.X += FMath::Sin(PI * StrikeAlpha) * 14.0f;
		LocalRot = FMath::Lerp(StartRot, EndRot, StrikeAlpha);
	}
	else if (T < 0.56f)
	{
		// Crisp follow-through hold with wrist twist
		const float HoldAlpha = (T - 0.34f) / 0.22f;
		LocalPos = FMath::Lerp(EndPos, EndPos + FVector(-2.0f, -Side * 3.5f, -2.5f), HoldAlpha);
		LocalRot = EndRot + FRotator(-4.0f * HoldAlpha, Side * 8.0f * HoldAlpha, -Side * 14.0f * HoldAlpha);
	}
	else
	{
		// Smooth holster return
		const float ReturnAlpha = FMath::InterpEaseInOut(0.0f, 1.0f, (T - 0.56f) / 0.44f, 2.0f);
		LocalPos = FMath::Lerp(EndPos + FVector(-2.0f, -Side * 3.5f, -2.5f), HolsterPos, ReturnAlpha);
		LocalRot = FMath::Lerp(EndRot + FRotator(-4.0f, Side * 8.0f, -Side * 14.0f), HolsterRot, ReturnAlpha);
	}

	// Subtle secondary vertical velocity lag on the katana pivot
	const float LagZ = FMath::Clamp(-GetVelocity().Z * 0.0035f, -3.5f, 3.5f);
	LocalPos.Z += LagZ;

	KatanaPivot->SetRelativeLocationAndRotation(LocalPos, LocalRot);
}

void AAscensionCharacter::UpdateMovementAudioAndVFX(float DeltaSeconds)
{
	if (ParkourComp == nullptr || bIsDead)
	{
		StopLoopingMovementAudio();
		return;
	}

	const float Speed2D = GetCurrentSpeed2D();
	const bool bSliding = ParkourComp->IsSliding() && !bInBossCinematic;
	const bool bWallRunning = ParkourComp->IsWallRunning() && !bInBossCinematic;
	const bool bWallClimbing = ParkourComp->IsWallClimbing() && !bInBossCinematic;
	const bool bGrappling = ParkourComp->IsGrappling() && !bInBossCinematic;

	auto UpdateModulatedLoop = [this](TObjectPtr<UAudioComponent>& CompPtr, USoundBase* SoundAsset, bool bShouldPlay, float TargetVol, float TargetPitch)
	{
		if (bShouldPlay && SoundAsset != nullptr)
		{
			if (CompPtr == nullptr)
			{
				CompPtr = UGameplayStatics::SpawnSound2D(this, SoundAsset, TargetVol, TargetPitch, 0.0f, nullptr, false, false);
			}
			if (CompPtr != nullptr)
			{
				if (!CompPtr->IsPlaying())
				{
					CompPtr->Play();
				}
				CompPtr->SetVolumeMultiplier(TargetVol);
				CompPtr->SetPitchMultiplier(TargetPitch);
			}
		}
		else if (CompPtr != nullptr && CompPtr->IsPlaying())
		{
			CompPtr->Stop();
		}
	};

	const float SlideSpeedFrac = FMath::Clamp(Speed2D / 1400.0f, 0.25f, 1.35f);
	UpdateModulatedLoop(SlideLoopAudioComp, SlideLoopSFX.Get(), bSliding, 0.42f * SlideSpeedFrac, 0.88f + 0.28f * SlideSpeedFrac);

	const float WallSpeedFrac = FMath::Clamp(Speed2D / 1500.0f, 0.4f, 1.25f);
	UpdateModulatedLoop(WallRunLoopAudioComp, WallRunLoopSFX.Get(), bWallRunning, 0.48f * WallSpeedFrac, 0.92f + 0.24f * WallSpeedFrac);

	const float GrappleSpeedFrac = FMath::Clamp(GetVelocity().Size() / 1500.0f, 0.4f, 1.3f);
	UpdateModulatedLoop(GrappleWinchAudioComp, GrappleWinchLoopSFX.Get(), bGrappling, 0.44f, 0.90f + 0.30f * GrappleSpeedFrac);

	const float HealthFrac = MaxHealth > KINDA_SMALL_NUMBER ? (CurrentHealth / MaxHealth) : 1.0f;
	const bool bLowHP = !bIsDead && HealthFrac > 0.0f && HealthFrac < 0.30f;
	UpdateModulatedLoop(LowHPHeartbeatAudioComp, LowHPHeartbeatLoopSFX.Get(), bLowHP, FMath::Lerp(0.62f, 0.25f, HealthFrac / 0.30f), FMath::Lerp(1.22f, 0.96f, HealthFrac / 0.30f));

	if (bSliding && SlideSparksVFX != nullptr)
	{
		SlideVFXAccum += DeltaSeconds;
		if (SlideVFXAccum >= 0.065f)
		{
			SlideVFXAccum = 0.0f;
			const FVector FeetLoc = GetActorLocation() - FVector(0.0f, 0.0f, 48.0f);
			UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, SlideSparksVFX.Get(), FeetLoc, (-GetVelocity()).Rotation(), FVector(0.75f));
		}
	}

	if (bWallRunning && WallRunSparksVFX != nullptr)
	{
		WallRunVFXAccum += DeltaSeconds;
		if (WallRunVFXAccum >= 0.06f)
		{
			WallRunVFXAccum = 0.0f;
			const FVector WallNorm = ParkourComp->GetCurrentWallNormal();
			const FVector ContactLoc = GetActorLocation() - WallNorm * 34.0f - FVector(0.0f, 0.0f, 25.0f);
			UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, WallRunSparksVFX.Get(), ContactLoc, WallNorm.Rotation(), FVector(0.75f));
		}
	}

	if (bWallClimbing)
	{
		WallClimbAudioAccum += DeltaSeconds;
		if (WallClimbAudioAccum >= 0.22f)
		{
			WallClimbAudioAccum = 0.0f;
			if (WallClimbGripSFX != nullptr)
			{
				UGameplayStatics::PlaySound2D(this, WallClimbGripSFX.Get(), 0.45f, FMath::RandRange(0.95f, 1.08f));
			}
			if (WallRunSparksVFX != nullptr)
			{
				const FVector HandLoc = GetActorLocation() + GetActorForwardVector() * 34.0f + FVector(0.0f, 0.0f, 24.0f);
				UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, WallRunSparksVFX.Get(), HandLoc, (-GetActorForwardVector()).Rotation(), FVector(0.5f));
			}
		}
	}
	else
	{
		WallClimbAudioAccum = 0.0f;
	}
}

void AAscensionCharacter::StopLoopingMovementAudio()
{
	auto SafeStop = [](TObjectPtr<UAudioComponent>& CompPtr)
	{
		if (CompPtr != nullptr && CompPtr->IsPlaying())
		{
			CompPtr->Stop();
		}
	};
	SafeStop(SlideLoopAudioComp);
	SafeStop(WallRunLoopAudioComp);
	SafeStop(GrappleWinchAudioComp);
	SafeStop(LowHPHeartbeatAudioComp);
}

float AAscensionCharacter::GetRunElapsedSeconds() const
{
	if (LockedClearTimeSeconds >= 0.0f)
	{
		return LockedClearTimeSeconds;
	}
	const UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, static_cast<float>(World->GetTimeSeconds() - RunStartWorldSeconds));
}

float AAscensionCharacter::GetMeleeReadyFraction() const
{
	const UWorld* World = GetWorld();
	if (World == nullptr || ParkourComp == nullptr)
	{
		return 1.0f;
	}
	const double Remaining = NextAllowedMeleeTime - World->GetTimeSeconds();
	if (Remaining <= 0.0)
	{
		return 1.0f;
	}
	const float Cooldown = FMath::Max(0.05f, ParkourComp->GetTuning().MeleeCooldown);
	return FMath::Clamp(1.0f - static_cast<float>(Remaining) / Cooldown, 0.0f, 1.0f);
}

void AAscensionCharacter::LockCompletedRunTime()
{
	if (LockedClearTimeSeconds < 0.0f)
	{
		LockedClearTimeSeconds = GetRunElapsedSeconds();
	}
}

void AAscensionCharacter::ResetRunStats()
{
	RunStartWorldSeconds = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : 0.0;
	LockedClearTimeSeconds = -1.0f;
	PeakSpeedCmS = 0.0f;
	WeakPointCritsCount = 0;
	DronesShatteredCount = 0;
	DeathsCount = 0;
}

void AAscensionCharacter::ApplyCameraRollTilt(EWallRunSide Side)
{
	if (ParkourComp != nullptr)
	{
		TargetCameraRoll = Side == EWallRunSide::Right
			? -ParkourComp->GetTuning().WallRunCameraRoll
			: ParkourComp->GetTuning().WallRunCameraRoll;
	}
}

void AAscensionCharacter::ClearCameraRollTilt()
{
	TargetCameraRoll = 0.0f;
}

void AAscensionCharacter::ToggleParkourDebug()
{
	bShowParkourDebug = !bShowParkourDebug;
	if (ParkourComp != nullptr)
	{
		ParkourComp->SetDebugEnabled(bShowParkourDebug);
	}
}
