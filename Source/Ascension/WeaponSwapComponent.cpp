// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeaponSwapComponent.h"
#include "AscensionCharacter.h"
#include "AscensionVFXHelper.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "ParkourMovementComponent.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "WeaponBase.h"
#include "WeaponConfigDataAsset.h"

namespace
{
	FAutoConsoleCommand ToggleWeaponDebugCommand(
		TEXT("Ascension.ToggleWeaponDebug"),
		TEXT("Toggles weapon pickup trace, hitscan tracer, ammo, and recoil-boost debug display."),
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
					APawn* Pawn = PlayerController != nullptr ? PlayerController->GetPawn() : nullptr;
					UWeaponSwapComponent* SwapComp = Pawn != nullptr ? Pawn->FindComponentByClass<UWeaponSwapComponent>() : nullptr;
					if (SwapComp != nullptr)
					{
						SwapComp->SetDebugEnabled(!SwapComp->IsDebugEnabled());
					}
				}
			}
		}));
}

UWeaponSwapComponent::UWeaponSwapComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UWeaponSwapComponent::BeginPlay()
{
	Super::BeginPlay();
	BroadcastAmmoState();
}

void UWeaponSwapComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ReloadTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void UWeaponSwapComponent::SetWeaponHoldPoint(USceneComponent* InWeaponHoldPoint)
{
	WeaponHoldPoint = InWeaponHoldPoint;
}

void UWeaponSwapComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bIsAnimatingPickup)
	{
		UpdatePickupAnimation(DeltaTime);
	}
	else
	{
		UpdateLootDetection();
	}

	UpdateReloadState(DeltaTime);
	UpdateProceduralTransforms(DeltaTime);
	UpdateCameraRecoilRecovery(DeltaTime);

	if (bDebugEnabled && GEngine != nullptr)
	{
		const AWeaponBase* Weapon = CurrentWeapon.Get();
		const FString WeaponTitle = Weapon != nullptr ? Weapon->GetDisplayName().ToString() : TEXT("None");
		const int32 Ammo = Weapon != nullptr ? Weapon->GetCurrentAmmo() : 0;
		const int32 Reserve = Weapon != nullptr ? Weapon->GetReserveAmmo() : 0;
		const FString ReloadStr = bIsReloading ? TEXT(" | RELOADING") : TEXT("");
		const FString PickupStr = bIsAnimatingPickup ? TEXT(" | EQUIPPING") : TEXT("");
		GEngine->AddOnScreenDebugMessage(
			static_cast<uint64>(GetUniqueID()) + 100,
			0.0f,
			FColor::Orange,
			FString::Printf(TEXT("Weapon: %s [%d / %d]%s%s"), *WeaponTitle, Ammo, Reserve, *ReloadStr, *PickupStr));
	}
}

void UWeaponSwapComponent::HandleInteractPressed()
{
	UpdateLootDetection();

	AWeaponBase* Target = HighlightedLootWeapon.Get();
	if (Target == nullptr || !Target->CanBePickedUpBy(GetOwner()) || bIsAnimatingPickup)
	{
		return;
	}

	if (CurrentWeapon != nullptr)
	{
		ThrowActiveWeapon(CurrentWeapon.Get(), true);
	}

	HighlightedLootWeapon = nullptr;
	OnLootPromptChanged.Broadcast(nullptr, FText::GetEmpty());
	StartPickup(Target);
}

void UWeaponSwapComponent::HandleFirePressed()
{
	if (bIsAnimatingPickup || IsKatanaSlashHolstering() || CurrentWeapon == nullptr)
	{
		return;
	}
	CurrentWeapon->StartFire();
}

void UWeaponSwapComponent::HandleFireReleased()
{
	if (CurrentWeapon != nullptr)
	{
		CurrentWeapon->StopFire();
	}
}

void UWeaponSwapComponent::HandleReloadPressed()
{
	if (bIsAnimatingPickup || bIsReloading || CurrentWeapon == nullptr || GetWorld() == nullptr)
	{
		return;
	}

	const UWeaponConfigDataAsset* Config = CurrentWeapon->GetWeaponConfig();
	if (Config == nullptr || !CurrentWeapon->CanReload())
	{
		return;
	}

	CurrentWeapon->CancelFiringState();

	bIsReloading = true;
	ReloadElapsed = 0.0f;
	ActiveReloadDuration = FMath::Max(0.1f, Config->ReloadDuration);
	bUseProceduralReload = (Config->ReloadMontage == nullptr);

	if (Config->ReloadMontage != nullptr)
	{
		PlayMontageSafe(Config->ReloadMontage.Get());
	}
	PlaySoundAtOwnerSafe(Config->ReloadMagOutSFX != nullptr ? Config->ReloadMagOutSFX.Get() : Config->ReloadSFX.Get());
	if (Config->ReloadMagOutSFX != nullptr && Config->ReloadSFX != nullptr && Config->ReloadMagOutSFX != Config->ReloadSFX)
	{
		PlaySoundAtOwnerSafe(Config->ReloadSFX.Get());
	}
	if (Config->ReloadVFX != nullptr && WeaponHoldPoint != nullptr)
	{
		UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(
			this,
			Config->ReloadVFX.Get(),
			WeaponHoldPoint->GetComponentLocation(),
			WeaponHoldPoint->GetComponentRotation());
	}

	GetWorld()->GetTimerManager().ClearTimer(ReloadTimerHandle);
	GetWorld()->GetTimerManager().SetTimer(ReloadTimerHandle, this, &UWeaponSwapComponent::FinishReload, ActiveReloadDuration, false);

	OnReloadStateChanged.Broadcast(true, ActiveReloadDuration);
}

void UWeaponSwapComponent::HandleThrowPressed()
{
	if (bIsAnimatingPickup && PendingPickupWeapon != nullptr)
	{
		ThrowActiveWeapon(PendingPickupWeapon.Get(), false);
		return;
	}

	if (CurrentWeapon != nullptr)
	{
		ThrowActiveWeapon(CurrentWeapon.Get(), true);
	}
}

void UWeaponSwapComponent::TriggerMeleePunch()
{
	CurrentMeleeOffset = FVector(18.0f, -12.0f, 3.5f);
	CurrentMeleeRotation = FRotator(-14.0f, -24.0f, 22.0f);
}

void UWeaponSwapComponent::TriggerKatanaHolsterDip(float Duration)
{
	KatanaHolsterDuration = FMath::Max(0.12f, Duration);
	KatanaHolsterRemaining = KatanaHolsterDuration;
	if (CurrentWeapon != nullptr)
	{
		// Stop trigger fire during the slash without touching bIsReloading or ReloadTimerHandle.
		CurrentWeapon->StopFire();
	}
}

void UWeaponSwapComponent::AddVelocityLagImpulse(const FVector& OffsetImpulse, float PitchImpulseDeg)
{
	ExternalLagOffset = (ExternalLagOffset + OffsetImpulse).BoundToBox(FVector(-8.0f, -6.0f, -8.0f), FVector(8.0f, 6.0f, 8.0f));
	ExternalLagPitch = FMath::Clamp(ExternalLagPitch + PitchImpulseDeg, -9.0f, 9.0f);
}

float UWeaponSwapComponent::GetReloadProgress() const
{
	if (!bIsReloading || ActiveReloadDuration <= KINDA_SMALL_NUMBER)
	{
		return 0.0f;
	}
	return FMath::Clamp(ReloadElapsed / ActiveReloadDuration, 0.0f, 1.0f);
}

void UWeaponSwapComponent::CancelActiveActionsForDeath()
{
	CancelReload(true);
	if (CurrentWeapon != nullptr)
	{
		CurrentWeapon->CancelFiringState();
	}
	if (bIsAnimatingPickup && PendingPickupWeapon != nullptr)
	{
		ThrowActiveWeapon(PendingPickupWeapon.Get(), false);
	}
	CurrentMeleeOffset = FVector::ZeroVector;
	CurrentMeleeRotation = FRotator::ZeroRotator;
	KatanaHolsterRemaining = 0.0f;
	CurrentVelocityLagOffset = FVector::ZeroVector;
	CurrentVelocityLagPitch = 0.0f;
	ExternalLagOffset = FVector::ZeroVector;
	ExternalLagPitch = 0.0f;
	PendingRecoilPitch = 0.0f;
	PendingRecoilYaw = 0.0f;
}

void UWeaponSwapComponent::AddLookInput(float YawInput, float PitchInput)
{
	PendingLookInput.X += YawInput;
	PendingLookInput.Y += PitchInput;

	// If the player actively compensates downward while camera recoil is elevated, release stored recovery
	// so recoil recovery does not over-pull below the player's manual aim adjustment.
	if (PendingRecoilPitch > 0.0f && PitchInput > 0.0f)
	{
		PendingRecoilPitch = FMath::Max(0.0f, PendingRecoilPitch - PitchInput * 1.5f);
	}
}

void UWeaponSwapComponent::UpdateLootDetection()
{
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (World == nullptr || Owner == nullptr)
	{
		return;
	}

	FVector ViewLocation = Owner->GetActorLocation();
	FRotator ViewRotation = Owner->GetActorRotation();
	if (!GetPlayerView(ViewLocation, ViewRotation))
	{
		return;
	}

	const FVector AimDir = ViewRotation.Vector();
	const FVector TraceEnd = ViewLocation + AimDir * PickupRange;

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(AscensionWeaponPickupTrace), false, Owner);
	QueryParams.AddIgnoredActor(Owner);
	if (CurrentWeapon != nullptr)
	{
		QueryParams.AddIgnoredActor(CurrentWeapon.Get());
	}

	AWeaponBase* DetectedWeapon = nullptr;

	FHitResult LineHit;
	const bool bLineHit = World->LineTraceSingleByChannel(LineHit, ViewLocation, TraceEnd, ECC_Visibility, QueryParams);
	if (bLineHit)
	{
		if (AWeaponBase* DirectWeapon = Cast<AWeaponBase>(LineHit.GetActor()))
		{
			if (DirectWeapon->CanBePickedUpBy(Owner))
			{
				DetectedWeapon = DirectWeapon;
			}
		}
	}

	if (DetectedWeapon == nullptr)
	{
		const float SweepLimit = bLineHit
			? FMath::Min(PickupRange, LineHit.Distance + PickupSphereRadius)
			: PickupRange;
		const FVector SweepEnd = ViewLocation + AimDir * SweepLimit;

		TArray<FHitResult> SweepHits;
		if (World->SweepMultiByChannel(
			SweepHits,
			ViewLocation,
			SweepEnd,
			FQuat::Identity,
			ECC_Visibility,
			FCollisionShape::MakeSphere(PickupSphereRadius),
			QueryParams))
		{
			float BestRayDistSq = TNumericLimits<float>::Max();
			for (const FHitResult& Hit : SweepHits)
			{
				AWeaponBase* Candidate = Cast<AWeaponBase>(Hit.GetActor());
				if (Candidate == nullptr || !Candidate->CanBePickedUpBy(Owner))
				{
					continue;
				}

				const float RayDistSq = FMath::PointDistToSegmentSquared(Candidate->GetActorLocation(), ViewLocation, TraceEnd);
				if (RayDistSq < BestRayDistSq)
				{
					BestRayDistSq = RayDistSq;
					DetectedWeapon = Candidate;
				}
			}
		}
	}

	if (bDebugEnabled)
	{
		DrawDebugLine(
			World,
			ViewLocation,
			bLineHit ? LineHit.ImpactPoint : TraceEnd,
			DetectedWeapon != nullptr ? FColor::Green : FColor::Silver,
			false,
			0.02f,
			0,
			0.8f);
	}

	if (DetectedWeapon != HighlightedLootWeapon.Get())
	{
		HighlightedLootWeapon = DetectedWeapon;
		OnLootPromptChanged.Broadcast(
			DetectedWeapon,
			DetectedWeapon != nullptr ? DetectedWeapon->GetDisplayName() : FText::GetEmpty());
	}
}

void UWeaponSwapComponent::StartPickup(AWeaponBase* TargetWeapon)
{
	if (TargetWeapon == nullptr)
	{
		return;
	}

	CancelReload(true);
	TargetWeapon->PrepareForPickup();
	TargetWeapon->SetOwningSwapComponent(this);

	PendingPickupWeapon = TargetWeapon;
	PickupStartTransform = TargetWeapon->GetActorTransform();
	PickupAnimElapsed = 0.0f;
	bIsAnimatingPickup = true;

	if (const UWeaponConfigDataAsset* Config = TargetWeapon->GetWeaponConfig())
	{
		PlaySoundAtOwnerSafe(Config->PickupSFX.Get());
	}
}

void UWeaponSwapComponent::UpdatePickupAnimation(float DeltaTime)
{
	AWeaponBase* PendingWeapon = PendingPickupWeapon.Get();
	if (PendingWeapon == nullptr)
	{
		bIsAnimatingPickup = false;
		return;
	}

	PickupAnimElapsed += DeltaTime;
	const float Duration = FMath::Max(0.01f, PickupAnimDuration);
	const float Alpha = FMath::Clamp(PickupAnimElapsed / Duration, 0.0f, 1.0f);
	const float EaseAlpha = FMath::InterpEaseOut(0.0f, 1.0f, Alpha, 2.5f);

	const FTransform TargetWorldTransform = GetDesiredEquippedWorldTransform(PendingWeapon->GetWeaponConfig());
	const FVector ArcOffset = FVector::UpVector * (FMath::Sin(PI * Alpha) * PickupArcHeight);
	const FVector NewLocation = FMath::Lerp(PickupStartTransform.GetLocation(), TargetWorldTransform.GetLocation(), EaseAlpha) + ArcOffset;
	const FQuat NewRotation = FQuat::Slerp(PickupStartTransform.GetRotation(), TargetWorldTransform.GetRotation(), EaseAlpha);

	PendingWeapon->SetActorLocationAndRotation(NewLocation, NewRotation, false, nullptr, ETeleportType::TeleportPhysics);

	if (Alpha >= 1.0f)
	{
		FinalizePendingPickup();
	}
}

void UWeaponSwapComponent::FinalizePendingPickup()
{
	AWeaponBase* Equipped = PendingPickupWeapon.Get();
	PendingPickupWeapon = nullptr;
	bIsAnimatingPickup = false;
	PickupAnimElapsed = 0.0f;

	if (Equipped == nullptr)
	{
		return;
	}

	CurrentWeapon = Equipped;
	CurrentKickOffset = FVector::ZeroVector;
	CurrentKickPitch = 0.0f;
	SmoothedSway = FVector2D::ZeroVector;

	Equipped->FinalizeEquip(WeaponHoldPoint.Get());

	if (const UWeaponConfigDataAsset* Config = Equipped->GetWeaponConfig())
	{
		PlayMontageSafe(Config->EquipMontage.Get());
	}

	OnWeaponEquipped.Broadcast(Equipped);
	BroadcastAmmoState();
}

void UWeaponSwapComponent::ThrowActiveWeapon(AWeaponBase* WeaponToThrow, bool bWasCurrent)
{
	if (WeaponToThrow == nullptr)
	{
		return;
	}

	CancelReload(true);
	WeaponToThrow->CancelFiringState();

	if (bWasCurrent)
	{
		CurrentWeapon = nullptr;
		CurrentKickOffset = FVector::ZeroVector;
		CurrentKickPitch = 0.0f;
	}
	else
	{
		PendingPickupWeapon = nullptr;
		bIsAnimatingPickup = false;
		PickupAnimElapsed = 0.0f;
	}

	AActor* Owner = GetOwner();
	FVector ViewLocation = Owner != nullptr ? Owner->GetActorLocation() : WeaponToThrow->GetActorLocation();
	FRotator ViewRotation = Owner != nullptr ? Owner->GetActorRotation() : WeaponToThrow->GetActorRotation();
	GetPlayerView(ViewLocation, ViewRotation);

	const FVector OwnerVelocity = Owner != nullptr ? Owner->GetVelocity() : FVector::ZeroVector;
	const FVector Forward = ViewRotation.Vector();
	const FVector LaunchVelocity = Forward * ThrowForce + OwnerVelocity + FVector::UpVector * 120.0f;
	const FVector AngularSpinDeg(
		FMath::RandRange(-110.0f, 110.0f),
		ThrowSpinSpeedDeg,
		FMath::RandRange(-160.0f, 160.0f));

	if (const UWeaponConfigDataAsset* Config = WeaponToThrow->GetWeaponConfig())
	{
		PlaySoundAtOwnerSafe(Config->ThrowSFX.Get());
	}

	WeaponToThrow->SetInstigator(Cast<APawn>(Owner));
	WeaponToThrow->LaunchAsThrown(Owner, LaunchVelocity, AngularSpinDeg);

	OnWeaponThrown.Broadcast(WeaponToThrow);
	BroadcastAmmoState();
}

void UWeaponSwapComponent::CancelReload(bool bStopMontage)
{
	if (!bIsReloading)
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ReloadTimerHandle);
	}

	if (bStopMontage && CurrentWeapon != nullptr)
	{
		if (const UWeaponConfigDataAsset* Config = CurrentWeapon->GetWeaponConfig())
		{
			if (Config->ReloadMontage != nullptr)
			{
				if (const ACharacter* OwnerChar = Cast<ACharacter>(GetOwner()))
				{
					USkeletalMeshComponent* FPMesh = OwnerChar->FindComponentByClass<USkeletalMeshComponent>();
					if (UAnimInstance* AnimInst = FPMesh != nullptr ? FPMesh->GetAnimInstance() : nullptr)
					{
						AnimInst->Montage_Stop(0.15f, Config->ReloadMontage.Get());
					}
				}
			}
		}
	}

	bIsReloading = false;
	bUseProceduralReload = false;
	ReloadElapsed = 0.0f;
	OnReloadStateChanged.Broadcast(false, 0.0f);
}

void UWeaponSwapComponent::FinishReload()
{
	if (!bIsReloading)
	{
		return;
	}

	bIsReloading = false;
	bUseProceduralReload = false;
	ReloadElapsed = 0.0f;

	if (CurrentWeapon != nullptr)
	{
		CurrentWeapon->ApplyReloadAmmo();
	}

	OnReloadStateChanged.Broadcast(false, 0.0f);
	BroadcastAmmoState();
}

void UWeaponSwapComponent::UpdateReloadState(float DeltaTime)
{
	if (bIsReloading)
	{
		ReloadElapsed += DeltaTime;
	}
}

void UWeaponSwapComponent::NotifyWeaponFired(const UWeaponConfigDataAsset* Config, const FVector& AimForward)
{
	if (Config == nullptr)
	{
		return;
	}

	PlayMontageSafe(Config->FireMontage.Get());

	CurrentKickOffset = (CurrentKickOffset + Config->ProceduralKickbackOffset).BoundToBox(
		FVector(-16.0f, -6.0f, -5.0f),
		FVector(4.0f, 6.0f, 6.0f));
	CurrentKickPitch = FMath::Clamp(CurrentKickPitch + Config->ProceduralKickbackPitch, -4.0f, 16.0f);

	if (APlayerController* PC = Cast<APlayerController>(Cast<APawn>(GetOwner()) != nullptr ? Cast<APawn>(GetOwner())->GetController() : nullptr))
	{
		const float RecoilPitch = Config->CameraRecoilPitch;
		const float RecoilYaw = FMath::RandRange(Config->CameraRecoilYawMin, Config->CameraRecoilYawMax);

		FRotator ControlRot = PC->GetControlRotation();
		const float NormalizedPitch = FRotator::NormalizeAxis(ControlRot.Pitch);
		const float ClampedTargetPitch = FMath::Clamp(NormalizedPitch + RecoilPitch, -69.0f, 79.0f);
		const float AppliedPitch = ClampedTargetPitch - NormalizedPitch;

		ControlRot.Pitch = ClampedTargetPitch;
		ControlRot.Yaw += RecoilYaw;
		PC->SetControlRotation(ControlRot);

		PendingRecoilPitch += AppliedPitch;
		PendingRecoilYaw += RecoilYaw;
	}

	if (Config->SelfKnockbackImpulse > 0.0f && GetOwner() != nullptr)
	{
		if (UParkourMovementComponent* Parkour = GetOwner()->FindComponentByClass<UParkourMovementComponent>())
		{
			Parkour->ApplyWeaponRecoilImpulse(
				-AimForward,
				Config->SelfKnockbackImpulse,
				Config->AirborneKnockbackMultiplier,
				Config->bCancelDownwardVelocityOnAirBoost,
				Config->GroundKnockbackMinUpwardZ,
				Config->GroundFrictionBypassTime,
				Config->GroundKnockbackThreshold);
		}
		if (Config->SelfKnockbackImpulse >= 500.0f)
		{
			if (AAscensionCharacter* AscensionChar = Cast<AAscensionCharacter>(GetOwner()))
			{
				AscensionChar->TriggerCameraShake(1.3f, 0.22f);
				AscensionChar->TriggerFOVImpulse(4.8f);
			}
		}
	}
}

void UWeaponSwapComponent::UpdateProceduralTransforms(float DeltaTime)
{
	if (KatanaHolsterRemaining > 0.0f)
	{
		KatanaHolsterRemaining = FMath::Max(0.0f, KatanaHolsterRemaining - DeltaTime);
	}

	AWeaponBase* Weapon = CurrentWeapon.Get();
	if (Weapon == nullptr || bIsAnimatingPickup)
	{
		PendingLookInput = FVector2D::ZeroVector;
		return;
	}

	const UWeaponConfigDataAsset* Config = Weapon->GetWeaponConfig();
	const float KickRecoverySpeed = Config != nullptr ? Config->ProceduralKickbackRecoverySpeed : 16.0f;
	CurrentKickOffset = FMath::VInterpTo(CurrentKickOffset, FVector::ZeroVector, DeltaTime, KickRecoverySpeed);
	CurrentKickPitch = FMath::FInterpTo(CurrentKickPitch, 0.0f, DeltaTime, KickRecoverySpeed);
	CurrentMeleeOffset = FMath::VInterpTo(CurrentMeleeOffset, FVector::ZeroVector, DeltaTime, 14.0f);
	CurrentMeleeRotation = FMath::RInterpTo(CurrentMeleeRotation, FRotator::ZeroRotator, DeltaTime, 14.0f);
	ExternalLagOffset = FMath::VInterpTo(ExternalLagOffset, FVector::ZeroVector, DeltaTime, 12.0f);
	ExternalLagPitch = FMath::FInterpTo(ExternalLagPitch, 0.0f, DeltaTime, 12.0f);

	FVector TargetVelLag = ExternalLagOffset;
	float TargetVelLagPitch = ExternalLagPitch;
	if (const ACharacter* OwnerCharForLag = Cast<ACharacter>(GetOwner()))
	{
		const UParkourMovementComponent* Parkour = OwnerCharForLag->FindComponentByClass<UParkourMovementComponent>();
		const float LagScale = Parkour != nullptr ? Parkour->GetTuning().WeaponVelocityLagScale : 0.0045f;
		const float MaxLagZ = Parkour != nullptr ? Parkour->GetTuning().MaxWeaponVelocityLagZ : 5.0f;
		const float VelZ = OwnerCharForLag->GetVelocity().Z;
		const float LagZ = FMath::Clamp(-VelZ * LagScale, -MaxLagZ, MaxLagZ);
		TargetVelLag.Z += LagZ;
		TargetVelLagPitch += LagZ * 0.85f;
	}
	CurrentVelocityLagOffset = FMath::VInterpTo(CurrentVelocityLagOffset, TargetVelLag, DeltaTime, 13.0f);
	CurrentVelocityLagPitch = FMath::FInterpTo(CurrentVelocityLagPitch, TargetVelLagPitch, DeltaTime, 13.0f);

	const float SwayScale = Config != nullptr ? Config->WeaponSwayAmount : 1.5f;
	const FVector2D ClampedLook(
		FMath::Clamp(PendingLookInput.X, -5.0f, 5.0f),
		FMath::Clamp(PendingLookInput.Y, -5.0f, 5.0f));
	const FVector2D TargetSway(-ClampedLook.X * SwayScale, ClampedLook.Y * SwayScale);
	SmoothedSway = FMath::Vector2DInterpTo(SmoothedSway, TargetSway, DeltaTime, 12.0f);
	PendingLookInput = FVector2D::ZeroVector;

	FVector BobOffset = FVector::ZeroVector;
	if (const ACharacter* OwnerChar = Cast<ACharacter>(GetOwner()))
	{
		const float Speed2D = OwnerChar->GetVelocity().Size2D();
		const UParkourMovementComponent* Parkour = OwnerChar->FindComponentByClass<UParkourMovementComponent>();
		const bool bOnGround = Parkour != nullptr ? (Parkour->IsMovingOnGround() && !Parkour->IsSliding()) : true;
		const float BobAmp = Config != nullptr ? Config->MovementBobAmplitude : 1.0f;
		if (bOnGround && Speed2D > 80.0f && BobAmp > 0.0f)
		{
			const float SpeedAlpha = FMath::Clamp(Speed2D / 900.0f, 0.0f, 1.35f);
			BobElapsed += DeltaTime * (8.5f + SpeedAlpha * 4.5f);
			BobOffset.Y = FMath::Sin(BobElapsed) * (0.9f * BobAmp * SpeedAlpha);
			BobOffset.Z = FMath::Abs(FMath::Cos(BobElapsed)) * (-0.75f * BobAmp * SpeedAlpha);
		}
		else
		{
			BobElapsed = 0.0f;
		}
	}

	FVector ReloadOffset = FVector::ZeroVector;
	float ReloadRoll = 0.0f;
	float ReloadPitch = 0.0f;
	if (bIsReloading && bUseProceduralReload && Config != nullptr)
	{
		const float Norm = FMath::Clamp(ReloadElapsed / FMath::Max(0.1f, ActiveReloadDuration), 0.0f, 1.0f);
		float Weight = 1.0f;
		if (Norm < 0.22f)
		{
			Weight = FMath::InterpEaseOut(0.0f, 1.0f, Norm / 0.22f, 2.2f);
		}
		else if (Norm > 0.78f)
		{
			Weight = 1.0f - FMath::InterpEaseIn(0.0f, 1.0f, (Norm - 0.78f) / 0.22f, 2.2f);
		}
		ReloadOffset = Config->ProceduralReloadDipOffset * Weight;
		ReloadRoll = Config->ProceduralReloadRollAngle * Weight;
		ReloadPitch = -14.0f * Weight;
	}

	FVector KatanaHolsterOffset = FVector::ZeroVector;
	FRotator KatanaHolsterRot = FRotator::ZeroRotator;
	if (KatanaHolsterRemaining > 0.0f && KatanaHolsterDuration > KINDA_SMALL_NUMBER)
	{
		const float SlashElapsed = 1.0f - FMath::Clamp(KatanaHolsterRemaining / KatanaHolsterDuration, 0.0f, 1.0f);
		float DipWeight = 1.0f;
		if (SlashElapsed < 0.24f)
		{
			DipWeight = FMath::InterpEaseOut(0.0f, 1.0f, SlashElapsed / 0.24f, 2.4f);
		}
		else if (SlashElapsed > 0.68f)
		{
			DipWeight = 1.0f - FMath::InterpEaseInOut(0.0f, 1.0f, (SlashElapsed - 0.68f) / 0.32f, 2.0f);
		}
		KatanaHolsterOffset = FVector(-10.0f, 9.0f, -27.0f) * DipWeight;
		KatanaHolsterRot = FRotator(-36.0f, 14.0f, 20.0f) * DipWeight;
	}

	const FTransform BaseEquip = Config != nullptr ? Config->HandEquipOffset : FTransform::Identity;
	const FVector SwayLoc(0.0f, SmoothedSway.X * 0.45f, -SmoothedSway.Y * 0.45f);
	const FVector FinalRelLoc = BaseEquip.GetLocation()
		+ CurrentKickOffset
		+ CurrentMeleeOffset
		+ SwayLoc
		+ BobOffset
		+ ReloadOffset
		+ CurrentVelocityLagOffset
		+ KatanaHolsterOffset;

	const FRotator CameraSpaceProcRot(
		CurrentKickPitch + CurrentMeleeRotation.Pitch + SmoothedSway.Y * 0.75f + ReloadPitch + CurrentVelocityLagPitch + KatanaHolsterRot.Pitch,
		CurrentMeleeRotation.Yaw + SmoothedSway.X * 0.9f + KatanaHolsterRot.Yaw,
		ReloadRoll + CurrentMeleeRotation.Roll + SmoothedSway.X * 0.6f + KatanaHolsterRot.Roll);
	const FQuat FinalRelRot = CameraSpaceProcRot.Quaternion() * BaseEquip.GetRotation();

	Weapon->SetActorRelativeTransform(
		FTransform(FinalRelRot, FinalRelLoc, BaseEquip.GetScale3D()),
		false,
		nullptr,
		ETeleportType::TeleportPhysics);
}

void UWeaponSwapComponent::UpdateCameraRecoilRecovery(float DeltaTime)
{
	if (FMath::IsNearlyZero(PendingRecoilPitch, 0.001f) && FMath::IsNearlyZero(PendingRecoilYaw, 0.001f))
	{
		PendingRecoilPitch = 0.0f;
		PendingRecoilYaw = 0.0f;
		return;
	}

	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	APlayerController* PC = OwnerPawn != nullptr ? Cast<APlayerController>(OwnerPawn->GetController()) : nullptr;
	if (PC == nullptr)
	{
		return;
	}

	const UWeaponConfigDataAsset* Config = CurrentWeapon != nullptr ? CurrentWeapon->GetWeaponConfig() : nullptr;
	const float RecoverySpeed = Config != nullptr ? Config->CameraRecoilRecoverySpeed : 10.0f;

	const float NewPendingPitch = FMath::FInterpTo(PendingRecoilPitch, 0.0f, DeltaTime, RecoverySpeed);
	const float NewPendingYaw = FMath::FInterpTo(PendingRecoilYaw, 0.0f, DeltaTime, RecoverySpeed);

	const float DeltaPitch = NewPendingPitch - PendingRecoilPitch;
	const float DeltaYaw = NewPendingYaw - PendingRecoilYaw;

	FRotator ControlRot = PC->GetControlRotation();
	ControlRot.Pitch = FMath::Clamp(FRotator::NormalizeAxis(ControlRot.Pitch) + DeltaPitch, -69.0f, 79.0f);
	ControlRot.Yaw += DeltaYaw;
	PC->SetControlRotation(ControlRot);

	PendingRecoilPitch = NewPendingPitch;
	PendingRecoilYaw = NewPendingYaw;
}

FTransform UWeaponSwapComponent::GetDesiredEquippedWorldTransform(const UWeaponConfigDataAsset* Config) const
{
	FTransform HoldWorld = WeaponHoldPoint != nullptr
		? WeaponHoldPoint->GetComponentTransform()
		: (GetOwner() != nullptr ? GetOwner()->GetActorTransform() : FTransform::Identity);
	if (Config != nullptr)
	{
		return Config->HandEquipOffset * HoldWorld;
	}
	return HoldWorld;
}

void UWeaponSwapComponent::BroadcastAmmoState() const
{
	if (CurrentWeapon != nullptr)
	{
		OnAmmoChanged.Broadcast(
			CurrentWeapon->GetCurrentAmmo(),
			CurrentWeapon->GetReserveAmmo(),
			CurrentWeapon->GetMagazineSize());
	}
	else
	{
		OnAmmoChanged.Broadcast(0, 0, 0);
	}
}

bool UWeaponSwapComponent::GetPlayerView(FVector& OutLocation, FRotator& OutRotation) const
{
	const AActor* Owner = GetOwner();
	if (Owner == nullptr)
	{
		return false;
	}

	if (const APawn* OwnerPawn = Cast<APawn>(Owner))
	{
		if (const AController* Controller = OwnerPawn->GetController())
		{
			Controller->GetPlayerViewPoint(OutLocation, OutRotation);
			return true;
		}
	}

	Owner->GetActorEyesViewPoint(OutLocation, OutRotation);
	return true;
}

void UWeaponSwapComponent::PlayMontageSafe(UAnimMontage* Montage) const
{
	if (Montage == nullptr)
	{
		return;
	}

	if (const ACharacter* OwnerChar = Cast<ACharacter>(GetOwner()))
	{
		for (UActorComponent* Comp : OwnerChar->GetComponents())
		{
			USkeletalMeshComponent* SkelMesh = Cast<USkeletalMeshComponent>(Comp);
			if (SkelMesh != nullptr && SkelMesh->IsVisible())
			{
				if (UAnimInstance* AnimInst = SkelMesh->GetAnimInstance())
				{
					AnimInst->Montage_Play(Montage);
					return;
				}
			}
		}
	}
}

void UWeaponSwapComponent::PlaySoundAtOwnerSafe(USoundBase* Sound) const
{
	if (Sound != nullptr && GetWorld() != nullptr && GetOwner() != nullptr)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetOwner()->GetActorLocation());
	}
}
