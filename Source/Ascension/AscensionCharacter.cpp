// Copyright Epic Games, Inc. All Rights Reserved.

#include "AscensionCharacter.h"
#include "AscensionBossBase.h"
#include "AscensionCloudSubsystem.h"
#include "AscensionHUD.h"
#include "CombatTargetComponent.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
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
		ParkourComp->OnWallRunStarted.AddDynamic(this, &AAscensionCharacter::HandleWallRunStarted);
		ParkourComp->OnWallRunEnded.AddDynamic(this, &AAscensionCharacter::HandleWallRunEnded);
		ParkourComp->OnGrappleStarted.AddUniqueDynamic(this, &AAscensionCharacter::HandleGrappleStarted);
		ParkourComp->SetDebugEnabled(bShowParkourDebug);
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
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);

	if (UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this))
	{
		Cloud->StartNewRun(true);
	}
}

void AAscensionCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearHitstop();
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
	const float SpeedFOV = FMath::Clamp((GetCurrentSpeed2D() - Tuning.MaxWalkSpeed) * Tuning.SpeedFOVScale, 0.0f, Tuning.MaxAdditionalFOV);
	FOVImpulseOffset = FMath::FInterpTo(FOVImpulseOffset, 0.0f, DeltaSeconds, 8.5f);
	const float TargetFOV = Tuning.BaseFieldOfView + SpeedFOV + FOVImpulseOffset;
	SmoothedFieldOfView = FMath::FInterpTo(SmoothedFieldOfView, TargetFOV, DeltaSeconds, Tuning.CameraFOVInterpSpeed);
	FirstPersonCameraComponent->SetFieldOfView(SmoothedFieldOfView);

	FRotator TargetCameraOffsetRotation(0.0f, 0.0f, TargetCameraRoll);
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

	FirstPersonCameraComponent->ClearAdditiveOffset();
	FirstPersonCameraComponent->AddAdditiveOffset(
      FTransform(SmoothedCameraOffsetRotation + CameraPunchRotation + ShakeOffset, FVector::ZeroVector), 0.0f);

	FVector TargetCameraLocation = CameraBaseRelativeLocation;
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
		FirstPersonCameraComponent->GetRelativeLocation(), TargetCameraLocation, DeltaSeconds, Tuning.CapsuleHeightInterpSpeed));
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
	ClearHitstop();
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
	SetBossCinematicState(false, nullptr);
	bIsDead = false;
	CurrentHealth = MaxHealth;
	NextAllowedMeleeTime = -100.0;
	DamageInvulnerabilityEndTime = World != nullptr ? World->GetTimeSeconds() + 0.35 : 0.0;
	CameraPunchRotation = FRotator::ZeroRotator;
	TargetCameraRoll = 0.0f;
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

	if (MeleeWhooshSFX != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, MeleeWhooshSFX.Get(), 0.52f, 1.48f);
	}

	CameraPunchRotation = FRotator(-3.0f, 2.2f, -3.5f);
	if (WeaponSwapComp != nullptr)
	{
		WeaponSwapComp->TriggerMeleePunch();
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

	if (!bHit || Hit.GetActor() == nullptr)
	{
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

	const bool bCombatDamageApplied = (AppliedDamage > 0.0f)
		&& ((CombatTarget != nullptr) || HitActor->IsA<APawn>());
	if (bCombatDamageApplied)
	{
		if (MeleeImpactSFX != nullptr)
		{
			UGameplayStatics::PlaySoundAtLocation(this, MeleeImpactSFX.Get(), Hit.ImpactPoint, 0.85f, 0.92f);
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
		TriggerHitstop(Tuning.MeleeHitstopDuration);
		TriggerCameraShake(1.4f, 0.24f);
		TriggerFOVImpulse(5.5f);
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
		GrappleRopeMID->SetScalarParameterValue(TEXT("GlowIntensity"), (11.0f + 7.0f * ConnectDecay) * EnergyPulse);
	}

	const int32 SegmentCount = GrappleRopeMesh->GetInstanceCount();
	TArray<FVector> Points;
	Points.SetNumUninitialized(SegmentCount + 1);
	for (int32 i = 0; i <= SegmentCount; ++i)
	{
		const float U = static_cast<float>(i) / static_cast<float>(SegmentCount);
		const float PinWeight = FMath::Sin(PI * U);
		FVector Offset = FVector::ZeroVector;

		if (bExtending)
		{
			// Subtle traveling whip while the strip shoots out toward the target.
			const float CastWave = FMath::Sin(U * PI * 2.5f - ExtendAlpha * 12.0f) * FMath::Sin(PI * ExtendAlpha);
			Offset = SideAxis * (CastWave * 6.0f * PinWeight) + UpAxis * (-FMath::Abs(CastWave) * 3.0f * PinWeight);
		}
		else if (ConnectDecay > 0.005f)
		{
			// Damped two-axis rope wiggle right when the hook latches onto the target.
			const float SideWiggle = FMath::Sin(TimeSinceConnect * 34.0f - U * PI * 3.0f) * 16.0f;
			const float UpWiggle = FMath::Sin(TimeSinceConnect * 28.0f - U * PI * 2.0f + 0.8f) * 9.0f;
			Offset = (SideAxis * SideWiggle + UpAxis * UpWiggle) * (PinWeight * ConnectDecay);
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
		UGameplayStatics::PlaySound2D(this, GrappleConnectSFX.Get(), 0.85f, 0.78f);
	}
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
