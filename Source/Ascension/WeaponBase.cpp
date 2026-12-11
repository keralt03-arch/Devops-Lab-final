// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeaponBase.h"
#include "AscensionHUD.h"
#include "CombatTargetComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "ParkourMovementComponent.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "WeaponSwapComponent.h"

AWeaponBase::AWeaponBase()
{
	PrimaryActorTick.bCanEverTick = false;

	CollisionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("CollisionBox"));
	RootComponent = CollisionBox;
	CollisionBox->SetBoxExtent(FVector(10.0f, 38.0f, 14.0f));
	CollisionBox->SetCollisionObjectType(ECC_PhysicsBody);
	CollisionBox->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	CollisionBox->SetCollisionResponseToAllChannels(ECR_Block);
	CollisionBox->SetNotifyRigidBodyCollision(true);
	CollisionBox->SetSimulatePhysics(true);
	CollisionBox->SetEnableGravity(true);
	CollisionBox->SetLinearDamping(0.25f);
	CollisionBox->SetAngularDamping(0.6f);
	CollisionBox->CanCharacterStepUpOn = ECB_No;

	StaticMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StaticMesh"));
	StaticMeshComp->SetupAttachment(CollisionBox);
	StaticMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StaticMeshComp->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::WorldSpaceRepresentation);
	StaticMeshComp->SetVisibility(false);

	SkeletalMeshComp = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SkeletalMesh"));
	SkeletalMeshComp->SetupAttachment(CollisionBox);
	SkeletalMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SkeletalMeshComp->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::WorldSpaceRepresentation);
	SkeletalMeshComp->SetVisibility(false);
}

void AWeaponBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshVisualAndBounds();
	if (!bAmmoInitialized)
	{
		InitializeAmmoFromConfig();
	}
}

void AWeaponBase::BeginPlay()
{
	Super::BeginPlay();
	CollisionBox->OnComponentHit.AddUniqueDynamic(this, &AWeaponBase::HandleCollisionHit);
	RefreshVisualAndBounds();
	if (!bAmmoInitialized)
	{
		InitializeAmmoFromConfig();
	}
}

void AWeaponBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearFireTimers();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ThrowIgnoreTimerHandle);
	}
	ClearThrowIgnore();
	Super::EndPlay(EndPlayReason);
}

void AWeaponBase::SetWeaponConfig(UWeaponConfigDataAsset* NewConfig, bool bResetAmmo)
{
	WeaponConfig = NewConfig;
	RefreshVisualAndBounds();
	if (bResetAmmo || !bAmmoInitialized)
	{
		InitializeAmmoFromConfig();
	}
}

void AWeaponBase::RefreshVisualAndBounds()
{
	const UWeaponConfigDataAsset* Config = WeaponConfig.Get();
	const bool bUseSkeletal = Config != nullptr && Config->SkeletalMesh != nullptr;
	const bool bUseStatic = !bUseSkeletal && Config != nullptr && Config->StaticMesh != nullptr;

	if (SkeletalMeshComp != nullptr)
	{
		SkeletalMeshComp->SetSkeletalMesh(bUseSkeletal ? Config->SkeletalMesh.Get() : nullptr);
		SkeletalMeshComp->SetVisibility(bUseSkeletal);
		SkeletalMeshComp->SetCastShadow(!bIsHeld);
		SkeletalMeshComp->SetFirstPersonPrimitiveType(bIsHeld
			? EFirstPersonPrimitiveType::FirstPerson
			: EFirstPersonPrimitiveType::WorldSpaceRepresentation);
	}

	if (StaticMeshComp != nullptr)
	{
		StaticMeshComp->SetStaticMesh(bUseStatic ? Config->StaticMesh.Get() : nullptr);
		StaticMeshComp->SetVisibility(bUseStatic);
		StaticMeshComp->SetCastShadow(!bIsHeld);
		StaticMeshComp->SetFirstPersonPrimitiveType(bIsHeld
			? EFirstPersonPrimitiveType::FirstPerson
			: EFirstPersonPrimitiveType::WorldSpaceRepresentation);
	}

	if (CollisionBox != nullptr && Config != nullptr)
	{
		FVector HalfExtent(10.0f, 38.0f, 14.0f);
		if (bUseSkeletal && Config->SkeletalMesh != nullptr)
		{
			const FBoxSphereBounds Bounds = Config->SkeletalMesh->GetBounds();
			HalfExtent = Bounds.BoxExtent + Bounds.Origin.GetAbs();
		}
		else if (bUseStatic && Config->StaticMesh != nullptr)
		{
			const FBoxSphereBounds Bounds = Config->StaticMesh->GetBounds();
			HalfExtent = Bounds.BoxExtent + Bounds.Origin.GetAbs();
		}

		HalfExtent.X = FMath::Clamp(HalfExtent.X, 6.0f, 65.0f);
		HalfExtent.Y = FMath::Clamp(HalfExtent.Y, 14.0f, 65.0f);
		HalfExtent.Z = FMath::Clamp(HalfExtent.Z, 8.0f, 45.0f);
		CollisionBox->SetBoxExtent(HalfExtent);
	}
}

void AWeaponBase::InitializeAmmoFromConfig()
{
	if (const UWeaponConfigDataAsset* Config = WeaponConfig.Get())
	{
		CurrentAmmo = Config->MagazineSize;
		ReserveAmmo = Config->MaxReserveAmmo;
		bAmmoInitialized = true;
	}
}

int32 AWeaponBase::GetMagazineSize() const
{
	return WeaponConfig != nullptr ? WeaponConfig->MagazineSize : 0;
}

FText AWeaponBase::GetDisplayName() const
{
	if (WeaponConfig != nullptr && !WeaponConfig->WeaponName.IsEmpty())
	{
		return WeaponConfig->WeaponName;
	}
	return FText::FromString(GetName());
}

bool AWeaponBase::CanBePickedUpBy(const AActor* Picker) const
{
	if (bIsHeld || bIsPickingUp || WeaponConfig == nullptr)
	{
		return false;
	}

	if (Picker != nullptr && Picker == ThrowerActor.Get() && GetWorld() != nullptr)
	{
		if (GetWorld()->GetTimeSeconds() < ThrowIgnoreEndTime)
		{
			return false;
		}
	}
	return true;
}

void AWeaponBase::SetOwningSwapComponent(UWeaponSwapComponent* InSwapComp)
{
	OwningSwapComp = InSwapComp;
}

FTransform AWeaponBase::GetMuzzleWorldTransform() const
{
	const UWeaponConfigDataAsset* Config = WeaponConfig.Get();
	if (Config == nullptr)
	{
		return GetActorTransform();
	}

	if (SkeletalMeshComp != nullptr && SkeletalMeshComp->IsVisible() && SkeletalMeshComp->DoesSocketExist(Config->MuzzleSocketName))
	{
		return SkeletalMeshComp->GetSocketTransform(Config->MuzzleSocketName);
	}

	if (StaticMeshComp != nullptr && StaticMeshComp->IsVisible() && StaticMeshComp->DoesSocketExist(Config->MuzzleSocketName))
	{
		return StaticMeshComp->GetSocketTransform(Config->MuzzleSocketName);
	}

	const USceneComponent* ReferenceComp = StaticMeshComp != nullptr && StaticMeshComp->IsVisible()
		? static_cast<const USceneComponent*>(StaticMeshComp.Get())
		: static_cast<const USceneComponent*>(SkeletalMeshComp.Get());
	if (ReferenceComp == nullptr)
	{
		ReferenceComp = GetRootComponent();
	}

	if (ReferenceComp == nullptr)
	{
		return GetActorTransform();
	}

	const FTransform BaseTransform = ReferenceComp->GetComponentTransform();
	const FVector WorldPos = BaseTransform.TransformPosition(Config->MuzzleLocalOffset);
	return FTransform(BaseTransform.GetRotation(), WorldPos, FVector::OneVector);
}

void AWeaponBase::PrepareForPickup()
{
	ClearFireTimers();
	bTriggerHeld = false;
	bWaitingForTriggerRelease = false;
	bCanDealThrowDamage = false;
	bIsHeld = false;
	bIsPickingUp = true;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ThrowIgnoreTimerHandle);
	}
	ClearThrowIgnore();

	if (CollisionBox != nullptr)
	{
		CollisionBox->SetSimulatePhysics(false);
		CollisionBox->SetEnableGravity(false);
		CollisionBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	if (StaticMeshComp != nullptr)
	{
		StaticMeshComp->SetCastShadow(false);
		StaticMeshComp->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	}
	if (SkeletalMeshComp != nullptr)
	{
		SkeletalMeshComp->SetCastShadow(false);
		SkeletalMeshComp->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	}
}

void AWeaponBase::FinalizeEquip(USceneComponent* AttachParent)
{
	bIsPickingUp = false;
	bIsHeld = true;

	if (AttachParent != nullptr)
	{
		AttachToComponent(AttachParent, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		if (WeaponConfig != nullptr)
		{
			SetActorRelativeTransform(WeaponConfig->HandEquipOffset);
		}
		else
		{
			SetActorRelativeTransform(FTransform::Identity);
		}
	}

	RefreshVisualAndBounds();
}

void AWeaponBase::LaunchAsThrown(AActor* Thrower, const FVector& LinearVelocity, const FVector& AngularVelocityDeg)
{
	ClearFireTimers();
	bTriggerHeld = false;
	bWaitingForTriggerRelease = false;
	bIsHeld = false;
	bIsPickingUp = false;
	bCanDealThrowDamage = true;

	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	OwningSwapComp.Reset();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ThrowIgnoreTimerHandle);
		ThrowIgnoreEndTime = World->GetTimeSeconds() + 0.35;
		World->GetTimerManager().SetTimer(ThrowIgnoreTimerHandle, this, &AWeaponBase::ClearThrowIgnore, 0.35f, false);
	}

	ClearThrowIgnore();
	ThrowerActor = Thrower;

	RefreshVisualAndBounds();

	if (CollisionBox != nullptr)
	{
		if (Thrower != nullptr)
		{
			CollisionBox->IgnoreActorWhenMoving(Thrower, true);
			if (const ACharacter* ThrowerChar = Cast<ACharacter>(Thrower))
			{
				if (UCapsuleComponent* Capsule = ThrowerChar->GetCapsuleComponent())
				{
					Capsule->IgnoreActorWhenMoving(this, true);
				}
			}
		}

		CollisionBox->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		CollisionBox->SetEnableGravity(true);
		CollisionBox->SetSimulatePhysics(true);
		CollisionBox->SetPhysicsLinearVelocity(LinearVelocity);
		CollisionBox->AddAngularImpulseInDegrees(AngularVelocityDeg, NAME_None, true);
	}
}

void AWeaponBase::ClearThrowIgnore()
{
	AActor* PriorThrower = ThrowerActor.Get();
	if (PriorThrower != nullptr)
	{
		if (CollisionBox != nullptr)
		{
			CollisionBox->IgnoreActorWhenMoving(PriorThrower, false);
		}
		if (const ACharacter* ThrowerChar = Cast<ACharacter>(PriorThrower))
		{
			if (UCapsuleComponent* Capsule = ThrowerChar->GetCapsuleComponent())
			{
				Capsule->IgnoreActorWhenMoving(this, false);
			}
		}
	}
	ThrowerActor.Reset();
}

void AWeaponBase::StartFire()
{
	bTriggerHeld = true;

	const UWeaponConfigDataAsset* Config = WeaponConfig.Get();
	UWorld* World = GetWorld();
	if (!bIsHeld || bIsPickingUp || Config == nullptr || World == nullptr)
	{
		return;
	}
	if (OwningSwapComp.IsValid() && OwningSwapComp->IsReloading())
	{
		return;
	}

	if ((Config->FireMode == EWeaponFireMode::SemiAuto || Config->FireMode == EWeaponFireMode::Burst) && bWaitingForTriggerRelease)
	{
		return;
	}

	const double Now = World->GetTimeSeconds();
	const float ShotInterval = Config->GetSecondsBetweenShots();

	if (Config->FireMode == EWeaponFireMode::SemiAuto)
	{
		if (Now >= NextAllowedFireTime)
		{
			bWaitingForTriggerRelease = true;
			if (TryExecuteSingleShot())
			{
				NextAllowedFireTime = Now + ShotInterval;
			}
		}
		return;
	}

	if (Config->FireMode == EWeaponFireMode::FullAuto)
	{
		if (Now >= NextAllowedFireTime)
		{
			if (TryExecuteSingleShot())
			{
				NextAllowedFireTime = Now + ShotInterval;
				World->GetTimerManager().SetTimer(AutoFireTimerHandle, this, &AWeaponBase::HandleFullAutoTick, ShotInterval, true);
			}
		}
		else
		{
			const float RemainingDelay = FMath::Max(0.01f, static_cast<float>(NextAllowedFireTime - Now));
			World->GetTimerManager().SetTimer(AutoFireTimerHandle, this, &AWeaponBase::HandleFullAutoTick, RemainingDelay, false);
		}
		return;
	}

	// Burst mode
	if (Now >= NextAllowedFireTime && BurstShotsRemaining <= 0)
	{
		bWaitingForTriggerRelease = true;
		BurstShotsRemaining = FMath::Max(1, Config->BurstCount);
		HandleBurstTick();
		if (BurstShotsRemaining > 0 && CurrentAmmo > 0)
		{
			World->GetTimerManager().SetTimer(
				BurstTimerHandle,
				this,
				&AWeaponBase::HandleBurstTick,
				FMath::Max(0.01f, Config->BurstShotInterval),
				true);
		}
	}
}

void AWeaponBase::StopFire()
{
	bTriggerHeld = false;
	bWaitingForTriggerRelease = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AutoFireTimerHandle);
	}
}

void AWeaponBase::CancelFiringState()
{
	bTriggerHeld = false;
	bWaitingForTriggerRelease = false;
	BurstShotsRemaining = 0;
	ClearFireTimers();
}

void AWeaponBase::ClearFireTimers()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AutoFireTimerHandle);
		World->GetTimerManager().ClearTimer(BurstTimerHandle);
	}
}

void AWeaponBase::HandleFullAutoTick()
{
	UWorld* World = GetWorld();
	const UWeaponConfigDataAsset* Config = WeaponConfig.Get();
	if (!bTriggerHeld || !bIsHeld || Config == nullptr || World == nullptr ||
		(OwningSwapComp.IsValid() && OwningSwapComp->IsReloading()))
	{
		if (World != nullptr)
		{
			World->GetTimerManager().ClearTimer(AutoFireTimerHandle);
		}
		return;
	}

	const double Now = World->GetTimeSeconds();
	if (Now + 0.001 < NextAllowedFireTime)
	{
		return;
	}

	if (TryExecuteSingleShot())
	{
		const float ShotInterval = Config->GetSecondsBetweenShots();
		NextAllowedFireTime = Now + ShotInterval;
		if (!World->GetTimerManager().IsTimerActive(AutoFireTimerHandle) ||
			!FMath::IsNearlyEqual(World->GetTimerManager().GetTimerRate(AutoFireTimerHandle), ShotInterval, 0.005f))
		{
			World->GetTimerManager().SetTimer(AutoFireTimerHandle, this, &AWeaponBase::HandleFullAutoTick, ShotInterval, true);
		}
	}
	else
	{
		World->GetTimerManager().ClearTimer(AutoFireTimerHandle);
	}
}

void AWeaponBase::HandleBurstTick()
{
	UWorld* World = GetWorld();
	const UWeaponConfigDataAsset* Config = WeaponConfig.Get();
	if (!bIsHeld || Config == nullptr || World == nullptr || BurstShotsRemaining <= 0 ||
		(OwningSwapComp.IsValid() && OwningSwapComp->IsReloading()))
	{
		BurstShotsRemaining = 0;
		if (World != nullptr)
		{
			World->GetTimerManager().ClearTimer(BurstTimerHandle);
		}
		return;
	}

	if (TryExecuteSingleShot())
	{
		--BurstShotsRemaining;
		if (BurstShotsRemaining <= 0 || CurrentAmmo <= 0)
		{
			BurstShotsRemaining = 0;
			World->GetTimerManager().ClearTimer(BurstTimerHandle);
			NextAllowedFireTime = World->GetTimeSeconds() + Config->GetSecondsBetweenShots();
		}
	}
	else
	{
		BurstShotsRemaining = 0;
		World->GetTimerManager().ClearTimer(BurstTimerHandle);
	}
}

bool AWeaponBase::TryExecuteSingleShot()
{
	const UWeaponConfigDataAsset* Config = WeaponConfig.Get();
	UWorld* World = GetWorld();
	if (Config == nullptr || World == nullptr || !OwningSwapComp.IsValid())
	{
		return false;
	}

	AActor* Wielder = OwningSwapComp->GetOwner();
	if (Wielder == nullptr)
	{
		return false;
	}

	if (CurrentAmmo <= 0)
	{
		const double Now = World->GetTimeSeconds();
		if (Now - LastEmptyClickTime >= 0.18)
		{
			LastEmptyClickTime = Now;
			PlaySoundSafe(Config->EmptyClickSFX.Get(), GetActorLocation());
		}

		if (Config->bAutoReloadOnEmpty && CanReload())
		{
			OwningSwapComp->HandleReloadPressed();
		}
		return false;
	}

	--CurrentAmmo;

	FVector ViewLocation = Wielder->GetActorLocation();
	FRotator ViewRotation = Wielder->GetActorRotation();
	APawn* WielderPawn = Cast<APawn>(Wielder);
	AController* WielderController = WielderPawn != nullptr ? WielderPawn->GetController() : nullptr;
	if (WielderController != nullptr)
	{
		WielderController->GetPlayerViewPoint(ViewLocation, ViewRotation);
	}
	else
	{
		Wielder->GetActorEyesViewPoint(ViewLocation, ViewRotation);
	}

	const FVector AimForward = ViewRotation.Vector();
	bool bAirborne = false;
	if (const ACharacter* WielderChar = Cast<ACharacter>(Wielder))
	{
		if (const UCharacterMovementComponent* MoveComp = WielderChar->GetCharacterMovement())
		{
			bAirborne = MoveComp->IsFalling();
		}
	}

	const float EffectiveSpreadDeg = Config->SpreadAngleDeg * (bAirborne ? Config->AirborneSpreadMultiplier : 1.0f);
	const float SpreadRad = FMath::DegreesToRadians(EffectiveSpreadDeg);
	const FTransform MuzzleTransform = GetMuzzleWorldTransform();
	const FVector MuzzleLocation = MuzzleTransform.GetLocation();

	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(AscensionWeaponFire), false, Wielder);
	TraceParams.AddIgnoredActor(this);
	TraceParams.AddIgnoredActor(Wielder);

	bool bAnyCombatHit = false;
	bool bAnyKill = false;
	ECombatHitResult BestHitResult = ECombatHitResult::ArmorDeflected;

	const int32 PelletCount = FMath::Max(1, Config->PelletsPerShot);
	for (int32 PelletIndex = 0; PelletIndex < PelletCount; ++PelletIndex)
	{
		const FVector ShotDirection = SpreadRad > KINDA_SMALL_NUMBER
			? FMath::VRandCone(AimForward, SpreadRad)
			: AimForward;
		const FVector TraceEnd = ViewLocation + ShotDirection * Config->MaxRange;

		FHitResult Hit;
		const bool bHit = World->LineTraceSingleByChannel(Hit, ViewLocation, TraceEnd, ECC_Visibility, TraceParams);
		const FVector ImpactPoint = bHit ? Hit.ImpactPoint : TraceEnd;

		if (Config->bUseProjectile && Config->ProjectileClass != nullptr)
		{
			const FVector ProjectileDir = (ImpactPoint - MuzzleLocation).GetSafeNormal();
			const FTransform SpawnTransform(ProjectileDir.Rotation(), MuzzleLocation, FVector::OneVector);
			FActorSpawnParameters SpawnParams;
			SpawnParams.Owner = Wielder;
			SpawnParams.Instigator = WielderPawn;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			World->SpawnActor<AActor>(Config->ProjectileClass, SpawnTransform, SpawnParams);
			continue;
		}

		if (bHit)
		{
			if (AActor* HitActor = Hit.GetActor())
			{
				UCombatTargetComponent* CombatTarget = HitActor->FindComponentByClass<UCombatTargetComponent>();
				float DamageMultiplier = 1.0f;
				ECombatHitResult PelletHitResult = ECombatHitResult::Normal;
				if (CombatTarget != nullptr)
				{
					PelletHitResult = CombatTarget->EvaluateHit(Hit, DamageMultiplier);
				}

				const float FinalPelletDamage = Config->DamagePerPellet * DamageMultiplier;
				const float AppliedDamage = UGameplayStatics::ApplyPointDamage(
					HitActor,
					FinalPelletDamage,
					ShotDirection,
					Hit,
					WielderController,
					this,
					UDamageType::StaticClass());

				const bool bCombatDamageApplied = (AppliedDamage > 0.0f)
					&& ((CombatTarget != nullptr) || HitActor->IsA<APawn>());
				if (bCombatDamageApplied)
				{
					if (!bAnyCombatHit)
					{
						bAnyCombatHit = true;
						BestHitResult = PelletHitResult;
					}
					else if (PelletHitResult == ECombatHitResult::WeakPointCrit ||
						(BestHitResult == ECombatHitResult::ArmorDeflected && PelletHitResult == ECombatHitResult::Normal))
					{
						BestHitResult = PelletHitResult;
					}

					const bool bTargetKilled = (CombatTarget != nullptr && CombatTarget->IsTargetDead())
						|| !IsValid(HitActor)
						|| HitActor->IsActorBeingDestroyed()
						|| HitActor->ActorHasTag(FName(TEXT("Dead")));
					bAnyKill = bAnyKill || bTargetKilled;
				}
			}

			if (UPrimitiveComponent* HitComp = Hit.GetComponent())
			{
				if (HitComp->IsSimulatingPhysics())
				{
					HitComp->AddImpulseAtLocation(ShotDirection * Config->HitPhysicsImpulse, Hit.ImpactPoint, Hit.BoneName);
				}
			}

			if (Config->ImpactVFX != nullptr)
			{
				if (UNiagaraComponent* ImpactComp = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
					World, Config->ImpactVFX.Get(), Hit.ImpactPoint, Hit.ImpactNormal.Rotation()))
				{
					ImpactComp->SetAffectDynamicIndirectLighting(false);
				}
			}
		}

		if (Config->TracerVFX != nullptr)
		{
			const FVector TracerDir = (ImpactPoint - MuzzleLocation).GetSafeNormal();
			if (UNiagaraComponent* TracerComp = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				World, Config->TracerVFX.Get(), MuzzleLocation, TracerDir.Rotation()))
			{
				TracerComp->SetAffectDynamicIndirectLighting(false);
				TracerComp->SetVectorParameter(TEXT("BeamEnd"), ImpactPoint);
			}
		}
		else
		{
			const bool bDebugWeapon = IsWeaponDebugEnabled();
			DrawDebugLine(
				World,
				MuzzleLocation,
				ImpactPoint,
				FColor(255, 195, 95),
				false,
				bDebugWeapon ? 0.45f : 0.06f,
				0,
				bDebugWeapon ? 1.5f : 0.9f);
		}
	}

	if (bAnyCombatHit)
	{
		if (const APlayerController* PC = Cast<APlayerController>(WielderController))
		{
			if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
			{
				HUD->TriggerHitmarker(BestHitResult, bAnyKill);
			}
		}
	}

	if (Config->MuzzleFlashVFX != nullptr)
	{
		if (UNiagaraComponent* MuzzleVFXComp = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			World, Config->MuzzleFlashVFX.Get(), MuzzleLocation, MuzzleTransform.Rotator()))
		{
			MuzzleVFXComp->SetAffectDynamicIndirectLighting(false);
		}
	}

	PlaySoundSafe(Config->FireSFX.Get(), MuzzleLocation);
	OwningSwapComp->NotifyWeaponFired(Config, AimForward);
	OwningSwapComp->BroadcastAmmoState();
	return true;
}

bool AWeaponBase::CanReload() const
{
	const UWeaponConfigDataAsset* Config = WeaponConfig.Get();
	if (Config == nullptr || CurrentAmmo >= Config->MagazineSize)
	{
		return false;
	}
	return Config->bInfiniteReserveAmmo || ReserveAmmo > 0;
}

bool AWeaponBase::ApplyReloadAmmo()
{
	const UWeaponConfigDataAsset* Config = WeaponConfig.Get();
	if (Config == nullptr || !CanReload())
	{
		return false;
	}

	const int32 Needed = Config->MagazineSize - CurrentAmmo;
	if (Config->bInfiniteReserveAmmo)
	{
		CurrentAmmo = Config->MagazineSize;
	}
	else
	{
		const int32 Loaded = FMath::Min(Needed, ReserveAmmo);
		CurrentAmmo += Loaded;
		ReserveAmmo -= Loaded;
	}
	return true;
}

bool AWeaponBase::IsWeaponDebugEnabled() const
{
	return OwningSwapComp.IsValid() && OwningSwapComp->IsDebugEnabled();
}

void AWeaponBase::PlaySoundSafe(USoundBase* Sound, const FVector& Location) const
{
	if (Sound != nullptr && GetWorld() != nullptr)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Location);
	}
}

void AWeaponBase::HandleCollisionHit(
	UPrimitiveComponent* HitComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	FVector NormalImpulse,
	const FHitResult& Hit)
{
	if (!bCanDealThrowDamage || OtherActor == nullptr || OtherActor == this || CollisionBox == nullptr)
	{
		return;
	}

	if (OtherActor == ThrowerActor.Get() && GetWorld() != nullptr && GetWorld()->GetTimeSeconds() < ThrowIgnoreEndTime)
	{
		return;
	}

	const UWeaponConfigDataAsset* Config = WeaponConfig.Get();
	const float MinImpactSpeed = Config != nullptr ? Config->MinThrowImpactSpeed : 450.0f;
	const float ThrowDamage = Config != nullptr ? Config->ThrowImpactDamage : 25.0f;
	const float ThrowImpulse = Config != nullptr ? Config->ThrowImpactPhysicsImpulse : 15000.0f;

	const FVector CurrentVelocity = CollisionBox->GetComponentVelocity();
	const float ImpactSpeed = CurrentVelocity.Size();
	if (ImpactSpeed < MinImpactSpeed)
	{
		bCanDealThrowDamage = false;
		return;
	}

	bCanDealThrowDamage = false;
	const FVector HitDir = CurrentVelocity.GetSafeNormal();
	AController* InstigatorController = GetInstigatorController();

	UCombatTargetComponent* CombatTarget = OtherActor->FindComponentByClass<UCombatTargetComponent>();
	float DamageMultiplier = 1.0f;
	ECombatHitResult ThrowHitResult = ECombatHitResult::Normal;
	if (CombatTarget != nullptr)
	{
		ThrowHitResult = CombatTarget->EvaluateHit(Hit, DamageMultiplier);
	}

	const float FinalThrowDamage = ThrowDamage * DamageMultiplier;
	const float AppliedDamage = UGameplayStatics::ApplyPointDamage(
		OtherActor,
		FinalThrowDamage,
		HitDir,
		Hit,
		InstigatorController,
		this,
		UDamageType::StaticClass());

	const bool bCombatDamageApplied = (AppliedDamage > 0.0f)
		&& ((CombatTarget != nullptr) || OtherActor->IsA<APawn>());
	if (bCombatDamageApplied)
	{
		const bool bTargetKilled = (CombatTarget != nullptr && CombatTarget->IsTargetDead())
			|| !IsValid(OtherActor)
			|| OtherActor->IsActorBeingDestroyed()
			|| OtherActor->ActorHasTag(FName(TEXT("Dead")));
		const APlayerController* PC = Cast<APlayerController>(InstigatorController);
		if (PC == nullptr)
		{
			PC = UGameplayStatics::GetPlayerController(this, 0);
		}
		if (PC != nullptr)
		{
			if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
			{
				HUD->TriggerHitmarker(ThrowHitResult, bTargetKilled);
			}
		}
	}

	if (OtherComp != nullptr && OtherComp->IsSimulatingPhysics())
	{
		OtherComp->AddImpulseAtLocation(HitDir * ThrowImpulse, Hit.ImpactPoint, Hit.BoneName);
	}
}
