// Copyright Epic Games, Inc. All Rights Reserved.

#include "AscensionBossBase.h"
#include "AscensionCharacter.h"
#include "AscensionCloudSubsystem.h"
#include "AscensionHUD.h"
#include "AscensionVFXHelper.h"
#include "CombatTargetComponent.h"
#include "SkyDroneEnemy.h"
#include "ParkourMovementComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 BossShockwaveSegments = 48;
	constexpr float BossInitialShockwaveRadius = 155.0f;

	FAutoConsoleCommand StartBossCommand(
		TEXT("Ascension.StartBoss"),
		TEXT("Starts the first AAscensionBossBase encounter in the current level."),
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

				TArray<AActor*> FoundBosses;
				UGameplayStatics::GetAllActorsOfClass(World, AAscensionBossBase::StaticClass(), FoundBosses);
				for (AActor* Actor : FoundBosses)
				{
					if (AAscensionBossBase* Boss = Cast<AAscensionBossBase>(Actor))
					{
						Boss->StartBossEncounter();
					}
				}
			}
		}));
}

AAscensionBossBase::AAscensionBossBase()
{
	PrimaryActorTick.bCanEverTick = true;

	Tags.AddUnique(FName(TEXT("GrapplePoint")));

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	BasePedestalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BasePedestalMesh"));
	BasePedestalMesh->SetupAttachment(SceneRoot);
	BasePedestalMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 45.0f));
	BasePedestalMesh->SetRelativeScale3D(FVector(2.5f, 2.5f, 0.90f));
	BasePedestalMesh->SetCollisionObjectType(ECC_WorldDynamic);
	BasePedestalMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	BasePedestalMesh->SetCollisionResponseToAllChannels(ECR_Block);
	BasePedestalMesh->ComponentTags.AddUnique(FName(TEXT("ArmorPlate")));

	RotatingBodyPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RotatingBodyPivot"));
	RotatingBodyPivot->SetupAttachment(SceneRoot);

	auto InitArmorPart = [](UStaticMeshComponent* Comp, USceneComponent* Parent, const FVector& RelLoc, const FRotator& RelRot, const FVector& RelScale)
	{
		Comp->SetupAttachment(Parent);
		Comp->SetRelativeLocationAndRotation(RelLoc, RelRot);
		Comp->SetRelativeScale3D(RelScale);
		Comp->SetCollisionObjectType(ECC_WorldDynamic);
		Comp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Comp->SetCollisionResponseToAllChannels(ECR_Block);
		Comp->ComponentTags.AddUnique(FName(TEXT("ArmorPlate")));
	};

	PelvisThrusterMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PelvisThrusterMesh"));
	InitArmorPart(PelvisThrusterMesh, RotatingBodyPivot, FVector(0.0f, 0.0f, 82.0f), FRotator::ZeroRotator, FVector(1.55f, 1.55f, 0.78f));

	TorsoArmorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TorsoArmorMesh"));
	InitArmorPart(TorsoArmorMesh, RotatingBodyPivot, FVector(0.0f, 0.0f, 198.0f), FRotator::ZeroRotator, FVector(1.85f, 1.95f, 1.90f));

	HeadVisorPivot = CreateDefaultSubobject<USceneComponent>(TEXT("HeadVisorPivot"));
	HeadVisorPivot->SetupAttachment(RotatingBodyPivot);
	HeadVisorPivot->SetRelativeLocation(FVector(18.0f, 0.0f, 308.0f));

	HeadVisorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadVisorMesh"));
	InitArmorPart(HeadVisorMesh, HeadVisorPivot, FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.95f, 1.05f, 0.72f));

	VisorOpticMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisorOpticMesh"));
	VisorOpticMesh->SetupAttachment(HeadVisorPivot);
	VisorOpticMesh->SetRelativeLocation(FVector(46.0f, 0.0f, 4.0f));
	VisorOpticMesh->SetRelativeScale3D(FVector(0.18f, 0.82f, 0.14f));
	VisorOpticMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VisorOpticMesh->SetCastShadow(false);
	VisorOpticMesh->SetAffectDynamicIndirectLighting(false);
	VisorOpticMesh->SetAffectDistanceFieldLighting(false);

	LeftShoulderPivot = CreateDefaultSubobject<USceneComponent>(TEXT("LeftShoulderPivot"));
	LeftShoulderPivot->SetupAttachment(RotatingBodyPivot);
	LeftShoulderPivot->SetRelativeLocation(FVector(6.0f, -144.0f, 252.0f));

	LeftPauldronMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftPauldronMesh"));
	InitArmorPart(LeftPauldronMesh, LeftShoulderPivot, FVector(0.0f, -18.0f, 18.0f), FRotator(0.0f, 0.0f, -12.0f), FVector(1.15f, 0.95f, 0.85f));

	LeftTurbineCageMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftTurbineCageMesh"));
	LeftTurbineCageMesh->SetupAttachment(LeftShoulderPivot);
	LeftTurbineCageMesh->SetRelativeLocation(FVector(18.0f, -14.0f, -28.0f));
	LeftTurbineCageMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	LeftForearmPivot = CreateDefaultSubobject<USceneComponent>(TEXT("LeftForearmPivot"));
	LeftForearmPivot->SetupAttachment(LeftShoulderPivot);
	LeftForearmPivot->SetRelativeLocation(FVector(16.0f, -42.0f, -48.0f));

	LeftForearmCannonMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftForearmCannonMesh"));
	InitArmorPart(LeftForearmCannonMesh, LeftForearmPivot, FVector(38.0f, -8.0f, -34.0f), FRotator::ZeroRotator, FVector(1.45f, 0.62f, 0.72f));

	RightShoulderPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RightShoulderPivot"));
	RightShoulderPivot->SetupAttachment(RotatingBodyPivot);
	RightShoulderPivot->SetRelativeLocation(FVector(6.0f, 144.0f, 252.0f));

	RightPauldronMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightPauldronMesh"));
	InitArmorPart(RightPauldronMesh, RightShoulderPivot, FVector(0.0f, 18.0f, 18.0f), FRotator(0.0f, 0.0f, 12.0f), FVector(1.15f, 0.95f, 0.85f));

	RightTurbineCageMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightTurbineCageMesh"));
	RightTurbineCageMesh->SetupAttachment(RightShoulderPivot);
	RightTurbineCageMesh->SetRelativeLocation(FVector(18.0f, 14.0f, -28.0f));
	RightTurbineCageMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	RightForearmPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RightForearmPivot"));
	RightForearmPivot->SetupAttachment(RightShoulderPivot);
	RightForearmPivot->SetRelativeLocation(FVector(16.0f, 42.0f, -48.0f));

	RightForearmCannonMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightForearmCannonMesh"));
	InitArmorPart(RightForearmCannonMesh, RightForearmPivot, FVector(38.0f, 8.0f, -34.0f), FRotator::ZeroRotator, FVector(1.45f, 0.62f, 0.72f));

	LeftFlankWeakPointMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftFlankWeakPointMesh"));
	LeftFlankWeakPointMesh->SetupAttachment(RotatingBodyPivot);
	LeftFlankWeakPointMesh->SetRelativeLocation(FVector(24.0f, -158.0f, 224.0f));
	LeftFlankWeakPointMesh->SetRelativeScale3D(FVector(0.92f, 0.92f, 0.92f));
	LeftFlankWeakPointMesh->SetCollisionObjectType(ECC_WorldDynamic);
	LeftFlankWeakPointMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	LeftFlankWeakPointMesh->SetCollisionResponseToAllChannels(ECR_Block);
	LeftFlankWeakPointMesh->SetCastShadow(false);
	LeftFlankWeakPointMesh->SetAffectDynamicIndirectLighting(false);
	LeftFlankWeakPointMesh->SetAffectDistanceFieldLighting(false);
	LeftFlankWeakPointMesh->ComponentTags.AddUnique(FName(TEXT("WeakPoint")));
	LeftFlankWeakPointMesh->ComponentTags.AddUnique(FName(TEXT("GrapplePoint")));

	RightFlankWeakPointMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightFlankWeakPointMesh"));
	RightFlankWeakPointMesh->SetupAttachment(RotatingBodyPivot);
	RightFlankWeakPointMesh->SetRelativeLocation(FVector(24.0f, 158.0f, 224.0f));
	RightFlankWeakPointMesh->SetRelativeScale3D(FVector(0.92f, 0.92f, 0.92f));
	RightFlankWeakPointMesh->SetCollisionObjectType(ECC_WorldDynamic);
	RightFlankWeakPointMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	RightFlankWeakPointMesh->SetCollisionResponseToAllChannels(ECR_Block);
	RightFlankWeakPointMesh->SetCastShadow(false);
	RightFlankWeakPointMesh->SetAffectDynamicIndirectLighting(false);
	RightFlankWeakPointMesh->SetAffectDistanceFieldLighting(false);
	RightFlankWeakPointMesh->ComponentTags.AddUnique(FName(TEXT("WeakPoint")));
	RightFlankWeakPointMesh->ComponentTags.AddUnique(FName(TEXT("GrapplePoint")));

	TopCoreShieldMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TopCoreShieldMesh"));
	TopCoreShieldMesh->SetupAttachment(RotatingBodyPivot);
	TopCoreShieldMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 322.0f));
	TopCoreShieldMesh->SetRelativeScale3D(FVector(1.38f, 1.38f, 0.22f));
	TopCoreShieldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TopCoreShieldMesh->ComponentTags.AddUnique(FName(TEXT("ArmorPlate")));

	auto CreateTopPetal = [&](int32 Index, TObjectPtr<USceneComponent>& OutPivot, TObjectPtr<UStaticMeshComponent>& OutMesh)
	{
		const float YawDeg = static_cast<float>(Index) * 90.0f;
		const FVector Dir = FRotator(0.0f, YawDeg, 0.0f).Vector();
		OutPivot = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("TopPetalPivot_%d"), Index));
		OutPivot->SetupAttachment(RotatingBodyPivot);
		OutPivot->SetRelativeLocationAndRotation(Dir * 62.0f + FVector(0.0f, 0.0f, 334.0f), FRotator(0.0f, YawDeg, 0.0f));

		OutMesh = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("TopPetalMesh_%d"), Index));
		InitArmorPart(OutMesh, OutPivot, FVector(-32.0f, 0.0f, 10.0f), FRotator(16.0f, 0.0f, 0.0f), FVector(0.72f, 0.68f, 0.24f));
	};

	CreateTopPetal(0, TopPetalPivot_0, TopPetalMesh_0);
	CreateTopPetal(1, TopPetalPivot_1, TopPetalMesh_1);
	CreateTopPetal(2, TopPetalPivot_2, TopPetalMesh_2);
	CreateTopPetal(3, TopPetalPivot_3, TopPetalMesh_3);

	TopCoreMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TopCoreMesh"));
	TopCoreMesh->SetupAttachment(RotatingBodyPivot);
	TopCoreMesh->SetRelativeLocation(TopCoreClosedRelLocation);
	TopCoreMesh->SetRelativeScale3D(FVector(1.05f, 1.05f, 1.05f));
	TopCoreMesh->SetCollisionObjectType(ECC_WorldDynamic);
	TopCoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TopCoreMesh->SetCollisionResponseToAllChannels(ECR_Block);
	TopCoreMesh->SetCastShadow(false);
	TopCoreMesh->SetAffectDynamicIndirectLighting(false);
	TopCoreMesh->SetAffectDistanceFieldLighting(false);
	TopCoreMesh->SetVisibility(false);
	TopCoreMesh->ComponentTags.AddUnique(FName(TEXT("WeakPoint")));
	TopCoreMesh->ComponentTags.AddUnique(FName(TEXT("HighWeakPoint")));
	TopCoreMesh->ComponentTags.AddUnique(FName(TEXT("GrapplePoint")));

	ShockwaveRingMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ShockwaveRingMesh"));
	ShockwaveRingMesh->SetupAttachment(SceneRoot);
	ShockwaveRingMesh->SetUsingAbsoluteLocation(true);
	ShockwaveRingMesh->SetUsingAbsoluteRotation(true);
	ShockwaveRingMesh->SetUsingAbsoluteScale(true);
	ShockwaveRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShockwaveRingMesh->SetCastShadow(false);
	ShockwaveRingMesh->SetAffectDynamicIndirectLighting(false);
	ShockwaveRingMesh->SetAffectDistanceFieldLighting(false);
	ShockwaveRingMesh->SetBoundsScale(12.0f);
	ShockwaveRingMesh->SetVisibility(false);

	BeamMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeamMesh"));
	BeamMesh->SetupAttachment(SceneRoot);
	BeamMesh->SetUsingAbsoluteLocation(true);
	BeamMesh->SetUsingAbsoluteRotation(true);
	BeamMesh->SetUsingAbsoluteScale(true);
	BeamMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BeamMesh->SetCastShadow(false);
	BeamMesh->SetAffectDynamicIndirectLighting(false);
	BeamMesh->SetAffectDistanceFieldLighting(false);
	BeamMesh->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMeshFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMeshFinder.Succeeded())
	{
		TorsoArmorMesh->SetStaticMesh(CubeMeshFinder.Object);
		HeadVisorMesh->SetStaticMesh(CubeMeshFinder.Object);
		VisorOpticMesh->SetStaticMesh(CubeMeshFinder.Object);
		LeftPauldronMesh->SetStaticMesh(CubeMeshFinder.Object);
		RightPauldronMesh->SetStaticMesh(CubeMeshFinder.Object);
		LeftForearmCannonMesh->SetStaticMesh(CubeMeshFinder.Object);
		RightForearmCannonMesh->SetStaticMesh(CubeMeshFinder.Object);
		TopPetalMesh_0->SetStaticMesh(CubeMeshFinder.Object);
		TopPetalMesh_1->SetStaticMesh(CubeMeshFinder.Object);
		TopPetalMesh_2->SetStaticMesh(CubeMeshFinder.Object);
		TopPetalMesh_3->SetStaticMesh(CubeMeshFinder.Object);
		ShockwaveRingMesh->SetStaticMesh(CubeMeshFinder.Object);
		BeamMesh->SetStaticMesh(CubeMeshFinder.Object);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMeshFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMeshFinder.Succeeded())
	{
		BasePedestalMesh->SetStaticMesh(CylinderMeshFinder.Object);
		PelvisThrusterMesh->SetStaticMesh(CylinderMeshFinder.Object);
		TopCoreShieldMesh->SetStaticMesh(CylinderMeshFinder.Object);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMeshFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMeshFinder.Succeeded())
	{
		LeftFlankWeakPointMesh->SetStaticMesh(SphereMeshFinder.Object);
		RightFlankWeakPointMesh->SetStaticMesh(SphereMeshFinder.Object);
		TopCoreMesh->SetStaticMesh(SphereMeshFinder.Object);
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> EmissiveMatFinder(TEXT("/Game/FirstPerson/Materials/M_DroneEmissive.M_DroneEmissive"));
	if (EmissiveMatFinder.Succeeded())
	{
		WeakPointBaseMaterial = EmissiveMatFinder.Object;
		HazardEffectBaseMaterial = EmissiveMatFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ArmorMatFinder(TEXT("/Game/FirstPerson/Materials/MI_DroneChassis.MI_DroneChassis"));
	if (ArmorMatFinder.Succeeded())
	{
		ArmorPlateMaterial = ArmorMatFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> ShockwaveSfxFinder(TEXT("/Engine/VREditor/Sounds/VR_teleport_Cue.VR_teleport_Cue"));
	if (ShockwaveSfxFinder.Succeeded())
	{
		ShockwaveSFX = ShockwaveSfxFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> BeamFireSfxFinder(TEXT("/Engine/VREditor/Sounds/UI/Laser_Pull.Laser_Pull"));
	if (BeamFireSfxFinder.Succeeded())
	{
		BeamFireSFX = BeamFireSfxFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> BeamHumSfxFinder(TEXT("/Engine/VREditor/Sounds/VR_WorldMoveLoop_01_Cue.VR_WorldMoveLoop_01_Cue"));
	if (BeamHumSfxFinder.Succeeded())
	{
		BeamHumSFX = BeamHumSfxFinder.Object;
		IntroRiseSFX = BeamHumSfxFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> PhaseDefeatSfxFinder(TEXT("/Game/Weapons/GrenadeLauncher/Audio/FirstPersonTemplateWeaponFire02.FirstPersonTemplateWeaponFire02"));
	if (PhaseDefeatSfxFinder.Succeeded())
	{
		PhaseShiftSFX = PhaseDefeatSfxFinder.Object;
		DefeatSFX = PhaseDefeatSfxFinder.Object;
		IntroArrivalSFX = PhaseDefeatSfxFinder.Object;
	}

	CombatTargetComp = CreateDefaultSubobject<UCombatTargetComponent>(TEXT("CombatTarget"));
	CombatTargetComp->bCanBeGrappled = true;
	CombatTargetComp->bGrantsMeleeBounce = true;
	CombatTargetComp->GrappleAttachComponent = nullptr;
	CombatTargetComp->WeakPointCoreComponent = nullptr;
	CombatTargetComp->WeakPointTag = FName(TEXT("WeakPoint"));
	CombatTargetComp->WeakPointDamageMultiplier = 2.0f;
	CombatTargetComp->HighValueWeakPointTag = FName(TEXT("HighWeakPoint"));
	CombatTargetComp->HighValueWeakPointDamageMultiplier = 2.5f;
	CombatTargetComp->ArmorPlateTag = FName(TEXT("ArmorPlate"));
	CombatTargetComp->ArmorDamageMultiplier = 0.1f;

	Phase2DroneOffsets = {
		FVector(460.0f, -520.0f, 430.0f),
		FVector(460.0f, 520.0f, 430.0f),
		FVector(-140.0f, 620.0f, 460.0f)
	};
}

void AAscensionBossBase::BeginPlay()
{
	Super::BeginPlay();

	Tags.AddUnique(FName(TEXT("GrapplePoint")));
	InitialWorldTransform = GetActorTransform();
	BaseMaxHealth = FMath::Max(100.0f, MaxHealth);

	if (ArmorPlateMaterial != nullptr)
	{
		UStaticMeshComponent* ArmorMeshes[] = {
			BasePedestalMesh.Get(),
			PelvisThrusterMesh.Get(),
			TorsoArmorMesh.Get(),
			HeadVisorMesh.Get(),
			LeftPauldronMesh.Get(),
			RightPauldronMesh.Get(),
			LeftTurbineCageMesh.Get(),
			RightTurbineCageMesh.Get(),
			LeftForearmCannonMesh.Get(),
			RightForearmCannonMesh.Get(),
			TopCoreShieldMesh.Get(),
			TopPetalMesh_0.Get(),
			TopPetalMesh_1.Get(),
			TopPetalMesh_2.Get(),
			TopPetalMesh_3.Get()
		};
		for (UStaticMeshComponent* ArmorComp : ArmorMeshes)
		{
			if (ArmorComp != nullptr && ArmorComp->GetMaterial(0) == nullptr)
			{
				ArmorComp->SetMaterial(0, ArmorPlateMaterial.Get());
			}
		}
	}

	auto SetupNonIndirectEmissiveComp = [](UPrimitiveComponent* Comp)
	{
		if (Comp != nullptr)
		{
			Comp->SetCastShadow(false);
			Comp->SetAffectDynamicIndirectLighting(false);
			Comp->SetAffectDistanceFieldLighting(false);
		}
	};

	SetupNonIndirectEmissiveComp(LeftFlankWeakPointMesh.Get());
	SetupNonIndirectEmissiveComp(RightFlankWeakPointMesh.Get());
	SetupNonIndirectEmissiveComp(TopCoreMesh.Get());
	SetupNonIndirectEmissiveComp(VisorOpticMesh.Get());
	SetupNonIndirectEmissiveComp(ShockwaveRingMesh.Get());
	SetupNonIndirectEmissiveComp(BeamMesh.Get());

	if (WeakPointBaseMaterial != nullptr)
	{
		if (LeftFlankWeakPointMesh != nullptr)
		{
			FlankWeakPointMID = LeftFlankWeakPointMesh->CreateDynamicMaterialInstance(0, WeakPointBaseMaterial.Get());
			if (RightFlankWeakPointMesh != nullptr && FlankWeakPointMID != nullptr)
			{
				RightFlankWeakPointMesh->SetMaterial(0, FlankWeakPointMID.Get());
			}
		}
		if (TopCoreMesh != nullptr)
		{
			TopCoreMID = TopCoreMesh->CreateDynamicMaterialInstance(0, WeakPointBaseMaterial.Get());
		}
		if (VisorOpticMesh != nullptr)
		{
			VisorOpticMID = VisorOpticMesh->CreateDynamicMaterialInstance(0, WeakPointBaseMaterial.Get());
		}
	}

	if (ThrusterPlumeVFX != nullptr && PelvisThrusterMesh != nullptr && ThrusterPlumeComp == nullptr)
	{
		ThrusterPlumeComp = UAscensionVFXLibrary::SpawnLumenSafeNiagaraAttached(
			ThrusterPlumeVFX.Get(),
			PelvisThrusterMesh.Get(),
			NAME_None,
			FVector(0.0f, 0.0f, -32.0f),
			FRotator(-90.0f, 0.0f, 0.0f),
			FVector(1.35f),
			false);
	}

	if (HazardEffectBaseMaterial != nullptr)
	{
		if (ShockwaveRingMesh != nullptr)
		{
			RingEffectMID = ShockwaveRingMesh->CreateDynamicMaterialInstance(0, HazardEffectBaseMaterial.Get());
		}
		if (BeamMesh != nullptr)
		{
			BeamEffectMID = BeamMesh->CreateDynamicMaterialInstance(0, HazardEffectBaseMaterial.Get());
		}
	}

	if (ShockwaveRingMesh != nullptr && ShockwaveRingMesh->GetInstanceCount() == 0)
	{
		for (int32 SegmentIndex = 0; SegmentIndex < BossShockwaveSegments; ++SegmentIndex)
		{
			ShockwaveRingMesh->AddInstance(FTransform::Identity, true);
		}
	}

	if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		PlayerChar->OnPlayerRespawned.AddUniqueDynamic(this, &AAscensionBossBase::HandlePlayerRespawned);
	}

	ResetBoss();

	if (!bStartDormant)
	{
		StartBossEncounter();
	}
}

void AAscensionBossBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DroneReplenishTimerHandle);
	}
	if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		PlayerChar->OnPlayerRespawned.RemoveDynamic(this, &AAscensionBossBase::HandlePlayerRespawned);
	}
	CleanupAddsAndHazards();
	Super::EndPlay(EndPlayReason);
}

void AAscensionBossBase::StartBossEncounter()
{
	if (IsEncounterActive() || IsDefeated())
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DroneReplenishTimerHandle);
	}

	if (UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this))
	{
		MaxHealth = FMath::Max(100.0f, BaseMaxHealth * Cloud->GetLiveTuning().BossHealthMultiplier);
		Cloud->NotifyBossEncounterStarted();
	}

	CurrentHealth = MaxHealth;
	CurrentPhase = 1;
	bTopCoreExposed = false;
	bNextAttackIsBeam = false;
	bShockwaveDealtDamage = false;
	bBeamDealtDamage = false;
	SetTopCoreExposed(false);

	if (!bHasPlayedIntro)
	{
		bHasPlayedIntro = true;
		bUseIntroGraceCooldown = true;
		EnterState(EBossState::IntroReveal);
		OnBossEncounterStarted.Broadcast();
		return;
	}

	if (RotatingBodyPivot != nullptr)
	{
		RotatingBodyPivot->SetRelativeLocation(FVector::ZeroVector);
		RotatingBodyPivot->SetVisibility(true, true);
	}
	if (CombatTargetComp != nullptr)
	{
		CombatTargetComp->bCanBeGrappled = true;
	}
	if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		PlayerChar->SetBossCinematicState(false, nullptr);
	}
	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
		{
			HUD->SetCinematicRevealMode(false);
			HUD->SetDemoComplete(false);
			HUD->SetTrackedBoss(this, BossDisplayName, Phase2HealthFraction);
		}
	}

	bUseIntroGraceCooldown = true;
	EnterState(EBossState::IdleRecover);
	PushBossHUDStatus();
	OnBossEncounterStarted.Broadcast();
}

void AAscensionBossBase::ResetBossForFullReplay()
{
	bHasPlayedIntro = false;
	ResetBoss();
}

void AAscensionBossBase::SkipIntroReveal()
{
	if (CurrentState == EBossState::IntroReveal && StateElapsed >= IntroMinSkipTime)
	{
		FinishIntroReveal();
	}
}

void AAscensionBossBase::FinishIntroReveal()
{
	if (CurrentState != EBossState::IntroReveal)
	{
		return;
	}

	if (ActiveIntroAudioComp != nullptr)
	{
		ActiveIntroAudioComp->Stop();
		ActiveIntroAudioComp = nullptr;
	}

	SetHazardVisualsHidden();

	if (RotatingBodyPivot != nullptr)
	{
		RotatingBodyPivot->SetRelativeLocation(FVector::ZeroVector);
		RotatingBodyPivot->SetVisibility(true, true);
	}

	if (CombatTargetComp != nullptr)
	{
		CombatTargetComp->bCanBeGrappled = true;
	}

	if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		PlayerChar->SetBossCinematicState(false, nullptr);
	}

	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
		{
			HUD->SetCinematicRevealMode(false);
			HUD->SetDemoComplete(false);
			HUD->SetTrackedBoss(this, BossDisplayName, Phase2HealthFraction);
		}
	}

	bUseIntroGraceCooldown = true;
	EnterState(EBossState::IdleRecover);
	PushBossHUDStatus();
}

void AAscensionBossBase::ResetBoss()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DroneReplenishTimerHandle);
	}

	CleanupAddsAndHazards();
	SetActorTransform(InitialWorldTransform, false, nullptr, ETeleportType::TeleportPhysics);

	if (RotatingBodyPivot != nullptr)
	{
		RotatingBodyPivot->SetRelativeRotation(FRotator::ZeroRotator);
		const bool bKeepSubmerged = !bHasPlayedIntro && bStartDormant;
		RotatingBodyPivot->SetRelativeLocation(bKeepSubmerged ? FVector(0.0f, 0.0f, -IntroSubmergeDepth) : FVector::ZeroVector);
		RotatingBodyPivot->SetVisibility(!bKeepSubmerged, true);
	}

	CurrentState = EBossState::Dormant;
	CurrentPhase = 1;
	if (const UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this))
	{
		MaxHealth = FMath::Max(100.0f, BaseMaxHealth * Cloud->GetLiveTuning().BossHealthMultiplier);
	}
	CurrentHealth = MaxHealth;
	StateElapsed = 0.0f;
	HitFlashRemaining = 0.0f;
	AnimClock = 0.0f;
	PetalOpenAlpha = 0.0f;
	HitFlinchPitch = 0.0f;
	HitFlinchYaw = 0.0f;
	HitShudderRemaining = 0.0f;
	DefeatElapsed = 0.0f;
	DefeatExplosionStage = 0;
	SmoothedLeftShoulderRot = FRotator::ZeroRotator;
	SmoothedRightShoulderRot = FRotator::ZeroRotator;
	SmoothedLeftForearmRot = FRotator::ZeroRotator;
	SmoothedRightForearmRot = FRotator::ZeroRotator;
	SmoothedTorsoPoseRot = FRotator::ZeroRotator;
	SmoothedBodyHoverZ = 0.0f;
	if (LowHPSmokeComp != nullptr)
	{
		LowHPSmokeComp->Deactivate();
	}
	bNextAttackIsBeam = false;
	bShockwaveDealtDamage = false;
	bBeamDealtDamage = false;
	bIntroArrivalTriggered = false;
	bUseIntroGraceCooldown = false;
	ShockwaveCurrentRadius = BossInitialShockwaveRadius;

	Tags.Remove(FName(TEXT("Dead")));
	Tags.AddUnique(FName(TEXT("GrapplePoint")));

	if (CombatTargetComp != nullptr)
	{
		CombatTargetComp->MarkDead(false);
		CombatTargetComp->bCanBeGrappled = false;
	}

	SetActorEnableCollision(true);
	SetActorHiddenInGame(false);
	SetActorTickEnabled(true);
	SetTopCoreExposed(false);
	UpdateDynamicMaterials(0.0f);

	if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		PlayerChar->SetBossCinematicState(false, nullptr);
	}

	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
		{
			HUD->SetCinematicRevealMode(false);
			HUD->ClearTrackedBoss();
			HUD->SetDemoComplete(false);
		}
	}
}

void AAscensionBossBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	AnimClock += DeltaTime;
	UpdateDynamicMaterials(DeltaTime);
	UpdateArticulatedPose(DeltaTime);

	if (CurrentState == EBossState::Dormant)
	{
		return;
	}

	if (CurrentState == EBossState::Defeated)
	{
		DefeatElapsed += DeltaTime;
		if (DefeatElapsed <= 1.45f && GetWorld() != nullptr)
		{
			const float StageThresholds[3] = { 0.30f, 0.72f, 1.15f };
			while (DefeatExplosionStage < 3 && DefeatElapsed >= StageThresholds[DefeatExplosionStage])
			{
				const FVector BurstOffset(
					FMath::RandRange(-110.0f, 110.0f),
					(DefeatExplosionStage == 0 ? -135.0f : (DefeatExplosionStage == 1 ? 135.0f : 0.0f)),
					180.0f + DefeatExplosionStage * 55.0f);
				const FVector BurstWorld = GetActorLocation() + GetActorRotation().RotateVector(BurstOffset);
				AAscensionStylizedFXActor::SpawnExpandingRing(
					GetWorld(),
					BurstWorld,
					FRotator::ZeroRotator,
					FLinearColor(1.0f, 0.45f, 0.12f, 1.0f),
					20.0f,
					210.0f,
					8.0f,
					0.30f);
				if (DefeatVFX != nullptr)
				{
					UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, DefeatVFX.Get(), BurstWorld, FRotator::ZeroRotator, FVector(0.8f));
				}
				if (DefeatSFX != nullptr)
				{
					UGameplayStatics::PlaySoundAtLocation(this, DefeatSFX.Get(), BurstWorld, 0.72f, 0.75f + DefeatExplosionStage * 0.15f);
				}
				++DefeatExplosionStage;
			}
		}
		return;
	}

	// Low-HP (<30%) joint electrical spark arcs & smoke
	const float HealthFrac = MaxHealth > KINDA_SMALL_NUMBER ? (CurrentHealth / MaxHealth) : 1.0f;
	if (HealthFrac < 0.30f && CurrentState != EBossState::IntroReveal)
	{
		if (LowHPSmokeComp == nullptr && DamageSmokeVFX != nullptr && TorsoArmorMesh != nullptr)
		{
			LowHPSmokeComp = UAscensionVFXLibrary::SpawnLumenSafeNiagaraAttached(
				DamageSmokeVFX.Get(),
				TorsoArmorMesh.Get(),
				NAME_None,
				FVector(0.0f, 0.0f, 45.0f),
				FRotator::ZeroRotator,
				FVector(1.1f),
				false);
		}
		else if (LowHPSmokeComp != nullptr && !LowHPSmokeComp->IsActive())
		{
			LowHPSmokeComp->Activate(true);
		}

		LowHPSparkAccum += DeltaTime;
		if (LowHPSparkAccum >= 0.42f)
		{
			LowHPSparkAccum = 0.0f;
			if (ArmorDeflectVFX != nullptr)
			{
				const USceneComponent* JointComp = FMath::RandBool() ? LeftShoulderPivot.Get() : RightShoulderPivot.Get();
				const FVector SparkLoc = JointComp != nullptr ? JointComp->GetComponentLocation() : (GetActorLocation() + FVector(0.0f, 0.0f, 220.0f));
				UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, ArmorDeflectVFX.Get(), SparkLoc);
			}
		}
	}

	StateElapsed += DeltaTime;
	const UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this);
	const float CloudCadence = Cloud != nullptr ? Cloud->GetLiveTuning().BossCadenceMultiplier : 1.0f;
	const float CadenceScale = ((CurrentPhase >= 2) ? FMath::Max(1.0f, Phase2CadenceMultiplier) : 1.0f) * CloudCadence;
	AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));

	switch (CurrentState)
	{
	case EBossState::IntroReveal:
	{
		const float RevealDuration = FMath::Max(0.8f, IntroRevealDuration);
		const float Alpha = FMath::Clamp(StateElapsed / RevealDuration, 0.0f, 1.0f);
		const float RiseAlpha = FMath::Clamp(Alpha / 0.78f, 0.0f, 1.0f);
		const float EasedZ = FMath::InterpEaseInOut(-IntroSubmergeDepth, 0.0f, RiseAlpha, 2.2f);

		if (RotatingBodyPivot != nullptr)
		{
			const float RiseRumbleZ = (RiseAlpha < 1.0f) ? (FMath::Sin(StateElapsed * 42.0f) * 4.5f * (1.0f - RiseAlpha)) : 0.0f;
			RotatingBodyPivot->SetRelativeLocation(FVector(0.0f, 0.0f, EasedZ + RiseRumbleZ));
			UpdateYawTracking(DeltaTime, 0.65f);
		}

		if (RiseAlpha < 0.85f && IntroSteamVFX != nullptr && FMath::Fmod(StateElapsed, 0.28f) < DeltaTime)
		{
			UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(
				this,
				IntroSteamVFX.Get(),
				GetActorLocation() + FVector(FMath::RandRange(-110.0f, 110.0f), FMath::RandRange(-110.0f, 110.0f), 42.0f));
		}

		if (RiseAlpha < 1.0f && PlayerChar != nullptr)
		{
			PlayerChar->TriggerCameraShake(0.42f, 0.16f);
		}

		if (!bIntroArrivalTriggered && Alpha >= 0.78f)
		{
			bIntroArrivalTriggered = true;
			if (ActiveIntroAudioComp != nullptr)
			{
				ActiveIntroAudioComp->Stop();
				ActiveIntroAudioComp = nullptr;
			}
			if (IntroArrivalSFX != nullptr && GetWorld() != nullptr)
			{
				UGameplayStatics::PlaySoundAtLocation(this, IntroArrivalSFX.Get(), GetActorLocation(), 1.15f, 0.62f);
			}
			if (PlayerChar != nullptr)
			{
				PlayerChar->TriggerCameraShake(1.9f, 0.45f);
				PlayerChar->TriggerFOVImpulse(5.5f);
			}
		}

		if (Alpha >= 0.78f)
		{
			const float PulseAlpha = FMath::Clamp((Alpha - 0.78f) / 0.22f, 0.0f, 1.0f);
			const float PulseRadius = FMath::Lerp(160.0f, 780.0f, PulseAlpha);
			UpdateShockwaveVisualRing(
				PulseRadius,
				42.0f * (1.0f - PulseAlpha * 0.45f),
				54.0f,
				2.3f * (1.0f - PulseAlpha * 0.65f),
				FLinearColor(1.0f, 0.42f, 0.10f, 1.0f));
		}

		if (StateElapsed >= RevealDuration)
		{
			FinishIntroReveal();
		}
		break;
	}

	case EBossState::IdleRecover:
	{
		UpdateYawTracking(DeltaTime, 1.0f);
		const float RecoverTime = bUseIntroGraceCooldown
			? FMath::Max(0.4f, IntroPostRevealGraceDuration)
			: FMath::Max(0.25f, IdleRecoverDuration / CadenceScale);
		if (StateElapsed >= RecoverTime)
		{
			bUseIntroGraceCooldown = false;
			const EBossState NextTelegraph = bNextAttackIsBeam ? EBossState::TelegraphBeam : EBossState::TelegraphShockwave;
			bNextAttackIsBeam = !bNextAttackIsBeam;
			EnterState(NextTelegraph);
		}
		break;
	}

	case EBossState::TelegraphShockwave:
	{
		UpdateYawTracking(DeltaTime, 0.75f);
		const float Duration = FMath::Max(0.25f, TelegraphShockwaveDuration / FMath::Lerp(1.0f, CadenceScale, 0.5f));
		const float Alpha = FMath::Clamp(StateElapsed / Duration, 0.0f, 1.0f);
		const float Pulse = 0.5f + 0.5f * FMath::Sin(Alpha * PI * 6.0f);
		const float Radius = FMath::Lerp(160.0f, 220.0f, Alpha);
		UpdateShockwaveVisualRing(Radius, 18.0f, 22.0f, 1.4f + Pulse * 1.1f, FLinearColor(1.0f, 0.55f, 0.08f, 1.0f));
		if (StateElapsed >= Duration)
		{
			EnterState(EBossState::ShockwaveActive);
		}
		break;
	}

	case EBossState::ShockwaveActive:
	{
		const float ExpandRate = ShockwaveExpandSpeed * CadenceScale;
		ShockwaveCurrentRadius += ExpandRate * DeltaTime;
		UpdateShockwaveVisualRing(
			ShockwaveCurrentRadius,
			ShockwaveDamageHeight * 0.92f,
			ShockwaveRingHalfThickness * 1.4f,
			2.2f,
			FLinearColor(1.0f, 0.30f, 0.06f, 1.0f));

		if (ShockwaveWakeVFX != nullptr)
		{
			ShockwaveWakeVFXAccum += DeltaTime;
			if (ShockwaveWakeVFXAccum >= 0.085f)
			{
				ShockwaveWakeVFXAccum = 0.0f;
				const FVector BossCenter = GetActorLocation();
				for (int32 Spoke = 0; Spoke < 4; ++Spoke)
				{
					const float AngleRad = FMath::DegreesToRadians(Spoke * 90.0f + ShockwaveCurrentRadius * 0.08f);
					const FVector WakeLoc = BossCenter + FVector(FMath::Cos(AngleRad), FMath::Sin(AngleRad), 0.0f) * ShockwaveCurrentRadius + FVector(0.0f, 0.0f, 12.0f);
					UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, ShockwaveWakeVFX.Get(), WakeLoc);
				}
			}
		}

		if (!bShockwaveDealtDamage && PlayerChar != nullptr && !PlayerChar->IsDead())
		{
			const FVector BossLoc = GetActorLocation();
			const FVector PlayerLoc = PlayerChar->GetActorLocation();
			const float PlayerDist2D = FVector::Dist2D(BossLoc, PlayerLoc);
			const UCapsuleComponent* Capsule = PlayerChar->GetCapsuleComponent();
			const float PlayerRadius = Capsule != nullptr ? Capsule->GetScaledCapsuleRadius() : 34.0f;
			const float PlayerHalfHeight = Capsule != nullptr ? Capsule->GetScaledCapsuleHalfHeight() : 96.0f;
			const float PlayerFeetZ = PlayerLoc.Z - PlayerHalfHeight;

			const float InnerRadius = FMath::Max(0.0f, ShockwaveCurrentRadius - ShockwaveRingHalfThickness - PlayerRadius * 0.65f);
			const float OuterRadius = ShockwaveCurrentRadius + ShockwaveRingHalfThickness + PlayerRadius * 0.65f;
			if (PlayerDist2D >= InnerRadius && PlayerDist2D <= OuterRadius && PlayerFeetZ < (BossLoc.Z + ShockwaveDamageHeight))
			{
				bShockwaveDealtDamage = true;
				UGameplayStatics::ApplyDamage(PlayerChar, ShockwaveDamage, nullptr, this, UDamageType::StaticClass());
			}
		}

		if (ShockwaveCurrentRadius >= ShockwaveMaxRadius)
		{
			EnterState(EBossState::IdleRecover);
		}
		break;
	}

	case EBossState::TelegraphBeam:
	{
		const float Duration = FMath::Max(0.25f, TelegraphBeamDuration / FMath::Lerp(1.0f, CadenceScale, 0.5f));
		const float Alpha = FMath::Clamp(StateElapsed / Duration, 0.0f, 1.0f);
		const FVector BossLoc = GetActorLocation();
		const FVector BeamOrigin(BossLoc.X, BossLoc.Y, BossLoc.Z + BeamHeightAboveFloor);

		float SightYaw = BeamCenterYaw;
		if (Alpha < 0.60f && PlayerChar != nullptr)
		{
			UpdateYawTracking(DeltaTime, 0.70f);
			const FVector ToPlayer = PlayerChar->GetActorLocation() - BossLoc;
			if (!ToPlayer.IsNearlyZero())
			{
				BeamCenterYaw = ToPlayer.Rotation().Yaw;
				const float CurrentBodyYaw = RotatingBodyPivot != nullptr ? RotatingBodyPivot->GetComponentRotation().Yaw : BeamCenterYaw;
				const float DeltaYaw = FRotator::NormalizeAxis(BeamCenterYaw - CurrentBodyYaw);
				BeamSweepSign = (DeltaYaw >= 0.0f) ? 1.0f : -1.0f;
			}
			SightYaw = BeamCenterYaw;
		}
		else
		{
			const float WindupAlpha = FMath::Clamp((Alpha - 0.60f) / 0.40f, 0.0f, 1.0f);
			BeamStartYaw = BeamCenterYaw - BeamSweepSign * (BeamSweepArcDeg * 0.5f);
			SightYaw = BeamCenterYaw + FRotator::NormalizeAxis(BeamStartYaw - BeamCenterYaw) * WindupAlpha;
		}

		const float Pulse = 0.5f + 0.5f * FMath::Sin(Alpha * PI * 8.0f);
		FVector UnusedEnd;
		UpdateBeamVisual(BeamOrigin, SightYaw, 0.06f, 1.5f + Pulse * 0.9f, FLinearColor(1.0f, 0.45f, 0.12f, 1.0f), UnusedEnd);

		if (StateElapsed >= Duration)
		{
			EnterState(EBossState::BeamSweepActive);
		}
		break;
	}

	case EBossState::BeamSweepActive:
	{
		const float Duration = FMath::Max(0.30f, BeamSweepDuration / CadenceScale);
		const float Alpha = FMath::Clamp(StateElapsed / Duration, 0.0f, 1.0f);
		const float CurrentBeamYaw = BeamStartYaw + BeamSweepSign * (BeamSweepArcDeg * Alpha);
		const FVector BossLoc = GetActorLocation();
		const FVector BeamOrigin(BossLoc.X, BossLoc.Y, BossLoc.Z + BeamHeightAboveFloor);

		if (RotatingBodyPivot != nullptr)
		{
			FRotator BodyRot = RotatingBodyPivot->GetComponentRotation();
			BodyRot.Yaw = CurrentBeamYaw;
			RotatingBodyPivot->SetWorldRotation(BodyRot);
		}

		FVector BeamEnd = BeamOrigin;
		UpdateBeamVisual(BeamOrigin, CurrentBeamYaw, 0.30f, 2.3f, FLinearColor(1.0f, 0.16f, 0.10f, 1.0f), BeamEnd);

		// Continuous scorch spark & smoke spray wherever the sweeping beam impacts cover pillars or perimeter walls
		if (BeamScorchVFX != nullptr && FVector::DistSquared(BeamOrigin, BeamEnd) < FMath::Square(BeamMaxRange - 15.0f))
		{
			BeamScorchVFXAccum += DeltaTime;
			if (BeamScorchVFXAccum >= 0.055f)
			{
				BeamScorchVFXAccum = 0.0f;
				const FRotator BackToBoss = (BeamOrigin - BeamEnd).Rotation();
				UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, BeamScorchVFX.Get(), BeamEnd, BackToBoss, FVector(0.95f));
			}
		}

		if (!bBeamDealtDamage && PlayerChar != nullptr && !PlayerChar->IsDead())
		{
			const UCapsuleComponent* Capsule = PlayerChar->GetCapsuleComponent();
			const float PlayerHalfHeight = Capsule != nullptr ? Capsule->GetScaledCapsuleHalfHeight() : 96.0f;
			const float PlayerRadius = Capsule != nullptr ? Capsule->GetScaledCapsuleRadius() : 34.0f;
			const FVector PlayerLoc = PlayerChar->GetActorLocation();
			const float PlayerMinZ = PlayerLoc.Z - PlayerHalfHeight;
			const float PlayerMaxZ = PlayerLoc.Z + PlayerHalfHeight;
			const float BeamMinZ = BeamOrigin.Z - BeamHitHalfRadius;
			const float BeamMaxZ = BeamOrigin.Z + BeamHitHalfRadius;

			// Sliding drops PlayerMaxZ to ~112 cm above arena floor while BeamMinZ sits at ~122 cm, dodging cleanly underneath.
			if (PlayerMaxZ >= BeamMinZ && PlayerMinZ <= BeamMaxZ)
			{
				const FVector Start2D(BeamOrigin.X, BeamOrigin.Y, 0.0f);
				const FVector End2D(BeamEnd.X, BeamEnd.Y, 0.0f);
				const FVector Player2D(PlayerLoc.X, PlayerLoc.Y, 0.0f);
				const float DistSq2D = FMath::PointDistToSegmentSquared(Player2D, Start2D, End2D);
				if (DistSq2D <= FMath::Square(BeamHitHalfRadius + PlayerRadius * 0.70f))
				{
					bBeamDealtDamage = true;
					UGameplayStatics::ApplyDamage(PlayerChar, BeamDamage, nullptr, this, UDamageType::StaticClass());
				}
			}
		}

		if (StateElapsed >= Duration)
		{
			EnterState(EBossState::IdleRecover);
		}
		break;
	}

	case EBossState::PhaseTransition:
	{
		if (StateElapsed >= PhaseTransitionDuration)
		{
			EnterState(EBossState::IdleRecover);
		}
		break;
	}

	default:
		break;
	}
}

void AAscensionBossBase::EnterState(EBossState NewState)
{
	CurrentState = NewState;
	StateElapsed = 0.0f;
	SetHazardVisualsHidden();

	switch (NewState)
	{
	case EBossState::IntroReveal:
		bIntroArrivalTriggered = false;
		bShockwaveDealtDamage = false;
		bBeamDealtDamage = false;
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(DroneReplenishTimerHandle);
		}
		if (CombatTargetComp != nullptr)
		{
			CombatTargetComp->bCanBeGrappled = false;
		}
		if (RotatingBodyPivot != nullptr)
		{
			RotatingBodyPivot->SetRelativeLocation(FVector(0.0f, 0.0f, -IntroSubmergeDepth));
			RotatingBodyPivot->SetVisibility(true, true);
		}
		if (IntroRiseSFX != nullptr && RotatingBodyPivot != nullptr)
		{
			ActiveIntroAudioComp = UGameplayStatics::SpawnSoundAttached(IntroRiseSFX.Get(), RotatingBodyPivot.Get());
			if (ActiveIntroAudioComp != nullptr)
			{
				ActiveIntroAudioComp->SetPitchMultiplier(0.62f);
				ActiveIntroAudioComp->SetVolumeMultiplier(0.85f);
			}
		}
		if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
		{
			PlayerChar->SetBossCinematicState(true, this);
		}
		if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		{
			if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
			{
				HUD->ClearTrackedBoss();
				HUD->SetDemoComplete(false);
				HUD->SetCinematicRevealMode(true, BossDisplayName, BossSubtitleText);
			}
		}
		break;

	case EBossState::TelegraphShockwave:
		bShockwaveDealtDamage = false;
		ShockwaveCurrentRadius = BossInitialShockwaveRadius;
		if (ShockwaveChargeSFX != nullptr && GetWorld() != nullptr)
		{
			UGameplayStatics::PlaySoundAtLocation(this, ShockwaveChargeSFX.Get(), GetActorLocation(), 0.85f, 1.0f);
		}
		PushBossHUDStatus();
		break;

	case EBossState::ShockwaveActive:
		bShockwaveDealtDamage = false;
		ShockwaveCurrentRadius = BossInitialShockwaveRadius;
		if (ShockwaveSFX != nullptr && GetWorld() != nullptr)
		{
			UGameplayStatics::PlaySoundAtLocation(this, ShockwaveSFX.Get(), GetActorLocation(), 1.0f, 0.72f);
		}
		if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
		{
			PlayerChar->TriggerCameraShake(1.6f, 0.35f);
		}
		break;

	case EBossState::TelegraphBeam:
		bBeamDealtDamage = false;
		BeamSweepSign = FMath::RandBool() ? 1.0f : -1.0f;
		if (const AActor* PlayerChar = UGameplayStatics::GetPlayerCharacter(this, 0))
		{
			const FVector Delta = PlayerChar->GetActorLocation() - GetActorLocation();
			if (!Delta.IsNearlyZero())
			{
				BeamCenterYaw = Delta.Rotation().Yaw;
			}
		}
		if (BeamTargetSirenSFX != nullptr && GetWorld() != nullptr)
		{
			UGameplayStatics::PlaySoundAtLocation(this, BeamTargetSirenSFX.Get(), GetActorLocation(), 0.82f, 1.0f);
		}
		PushBossHUDStatus();
		break;

	case EBossState::BeamSweepActive:
		bBeamDealtDamage = false;
		BeamStartYaw = BeamCenterYaw - BeamSweepSign * (BeamSweepArcDeg * 0.5f);
		if (BeamFireSFX != nullptr && GetWorld() != nullptr)
		{
			UGameplayStatics::PlaySoundAtLocation(this, BeamFireSFX.Get(), GetActorLocation(), 0.9f, 0.85f);
		}
		if (BeamHumSFX != nullptr && BeamMesh != nullptr)
		{
			ActiveBeamAudioComp = UGameplayStatics::SpawnSoundAttached(BeamHumSFX.Get(), BeamMesh.Get());
			if (ActiveBeamAudioComp != nullptr)
			{
				ActiveBeamAudioComp->SetPitchMultiplier(0.92f);
			}
		}
		break;

	case EBossState::PhaseTransition:
		CurrentPhase = 2;
		SetTopCoreExposed(true);
		ApplyPhaseTransitionPushback();
		SpawnPhase2Drones(FMath::Max(1, Phase2DroneOffsets.Num()));
		if (PhaseShiftSFX != nullptr && GetWorld() != nullptr)
		{
			UGameplayStatics::PlaySoundAtLocation(this, PhaseShiftSFX.Get(), GetActorLocation(), 1.15f, 0.85f);
		}
		if (PetalHydraulicSFX != nullptr && GetWorld() != nullptr)
		{
			UGameplayStatics::PlaySoundAtLocation(this, PetalHydraulicSFX.Get(), GetActorLocation() + FVector(0.0f, 0.0f, 320.0f), 0.95f, 1.0f);
		}
		if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
		{
			PlayerChar->TriggerCameraShake(2.2f, 0.45f);
			PlayerChar->TriggerFOVImpulse(6.0f);
		}
		if (PhaseShiftVFX != nullptr && GetWorld() != nullptr)
		{
			if (UNiagaraComponent* VFX = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				GetWorld(), PhaseShiftVFX.Get(), GetActorLocation() + FVector(0.0f, 0.0f, 240.0f)))
			{
				VFX->SetAffectDynamicIndirectLighting(false);
			}
		}
		OnBossPhaseChanged.Broadcast(2);
		if (UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this))
		{
			Cloud->NotifyBossPhaseChanged(2, CurrentHealth);
		}
		PushBossHUDStatus();
		break;

	case EBossState::IdleRecover:
		if (CombatTargetComp != nullptr)
		{
			CombatTargetComp->bCanBeGrappled = true;
		}
		PushBossHUDStatus();
		break;

	default:
		break;
	}
}

float AAscensionBossBase::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (IsInvulnerable() || DamageAmount <= 0.0f)
	{
		return 0.0f;
	}

	const float AppliedDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (AppliedDamage <= 0.0f)
	{
		return 0.0f;
	}

	CurrentHealth = FMath::Clamp(CurrentHealth - AppliedDamage, 0.0f, MaxHealth);
	HitFlashRemaining = HitFlashDuration;

	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID) && CombatTargetComp != nullptr)
	{
		const FPointDamageEvent& PointEvent = static_cast<const FPointDamageEvent&>(DamageEvent);
		float EvalMult = 1.0f;
		const ECombatHitResult ZoneResult = CombatTargetComp->EvaluateHit(PointEvent.HitInfo, EvalMult);
		if (ZoneResult == ECombatHitResult::WeakPointCrit)
		{
			HitFlinchPitch = -8.5f;
			const FVector LocalImpact = RotatingBodyPivot != nullptr
				? RotatingBodyPivot->GetComponentTransform().InverseTransformPosition(PointEvent.HitInfo.ImpactPoint)
				: FVector::ZeroVector;
			HitFlinchYaw = (LocalImpact.Y >= 0.0f) ? -10.5f : 10.5f;
			if (CritFlareVFX != nullptr)
			{
				UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, CritFlareVFX.Get(), PointEvent.HitInfo.ImpactPoint, PointEvent.HitInfo.ImpactNormal.Rotation());
			}
		}
		else if (ZoneResult == ECombatHitResult::ArmorDeflected)
		{
			HitShudderRemaining = 0.10f;
			if (ArmorDeflectVFX != nullptr)
			{
				UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, ArmorDeflectVFX.Get(), PointEvent.HitInfo.ImpactPoint, PointEvent.HitInfo.ImpactNormal.Rotation());
			}
		}
	}

	UpdateDynamicMaterials(0.0f);

	if (CurrentHealth <= 0.0f)
	{
		HandleBossDefeated();
		return AppliedDamage;
	}

	if (CurrentPhase == 1 && CurrentHealth <= (MaxHealth * Phase2HealthFraction))
	{
		EnterState(EBossState::PhaseTransition);
	}
	else
	{
		PushBossHUDStatus();
	}

	return AppliedDamage;
}

void AAscensionBossBase::UpdateYawTracking(float DeltaTime, float SpeedMultiplier)
{
	if (RotatingBodyPivot == nullptr)
	{
		return;
	}

	const AActor* PlayerChar = UGameplayStatics::GetPlayerCharacter(this, 0);
	if (PlayerChar == nullptr)
	{
		return;
	}

	const FVector ToPlayer = PlayerChar->GetActorLocation() - GetActorLocation();
	if (ToPlayer.SizeSquared2D() <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	FRotator CurrentRot = RotatingBodyPivot->GetComponentRotation();
	const FRotator DesiredRot(0.0f, ToPlayer.Rotation().Yaw, 0.0f);
	const float TrackSpeed = FMath::Max(0.0f, YawTrackSpeedDegPerSec * SpeedMultiplier);
	RotatingBodyPivot->SetWorldRotation(FMath::RInterpConstantTo(CurrentRot, DesiredRot, DeltaTime, TrackSpeed));
}

void AAscensionBossBase::UpdateShockwaveVisualRing(
	float Radius,
	float WallHeight,
	float RadialThickness,
	float GlowStrength,
	const FLinearColor& RingColor)
{
	if (ShockwaveRingMesh == nullptr || ShockwaveRingMesh->GetInstanceCount() <= 0)
	{
		return;
	}

	if (RingEffectMID != nullptr)
	{
		RingEffectMID->SetVectorParameterValue(TEXT("EmissiveColor"), RingColor);
		RingEffectMID->SetScalarParameterValue(TEXT("GlowIntensity"), GlowStrength);
		RingEffectMID->SetScalarParameterValue(TEXT("HitFlash"), 0.0f);
	}

	const int32 SegmentCount = ShockwaveRingMesh->GetInstanceCount();
	const FVector Center = GetActorLocation();
	const float SegmentArcLen = (2.0f * PI * Radius / static_cast<float>(SegmentCount)) * 1.06f;

	for (int32 Index = 0; Index < SegmentCount; ++Index)
	{
		const float AngleRad = (2.0f * PI * static_cast<float>(Index)) / static_cast<float>(SegmentCount);
		const FVector RadialDir(FMath::Cos(AngleRad), FMath::Sin(AngleRad), 0.0f);
		const FVector SegPos = Center + RadialDir * Radius + FVector(0.0f, 0.0f, WallHeight * 0.5f);
		const FRotator SegRot(0.0f, FMath::RadiansToDegrees(AngleRad), 0.0f);
		const FVector SegScale(
			FMath::Max(0.05f, RadialThickness / 100.0f),
			FMath::Max(0.05f, SegmentArcLen / 100.0f),
			FMath::Max(0.05f, WallHeight / 100.0f));
		ShockwaveRingMesh->UpdateInstanceTransform(Index, FTransform(SegRot, SegPos, SegScale), true, Index == (SegmentCount - 1), true);
	}

	ShockwaveRingMesh->SetVisibility(true);
}

void AAscensionBossBase::UpdateBeamVisual(
	const FVector& WorldStart,
	float YawDeg,
	float ThicknessScale,
	float GlowStrength,
	const FLinearColor& BeamColor,
	FVector& OutWorldEnd)
{
	const FVector Dir = FRotator(0.0f, YawDeg, 0.0f).Vector().GetSafeNormal2D();
	const FVector TraceStart = WorldStart + Dir * 115.0f;
	const FVector TraceEnd = WorldStart + Dir * BeamMaxRange;
	OutWorldEnd = TraceEnd;

	if (UWorld* World = GetWorld())
	{
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(BossBeamCoverTrace), false, this);
		if (const AActor* PlayerChar = UGameplayStatics::GetPlayerCharacter(this, 0))
		{
			QueryParams.AddIgnoredActor(PlayerChar);
		}
		for (const TWeakObjectPtr<ASkyDroneEnemy>& DronePtr : SpawnedDrones)
		{
			if (const ASkyDroneEnemy* Drone = DronePtr.Get())
			{
				QueryParams.AddIgnoredActor(Drone);
			}
		}

		FHitResult CoverHit;
		if (World->LineTraceSingleByChannel(CoverHit, TraceStart, TraceEnd, ECC_Visibility, QueryParams) && CoverHit.bBlockingHit)
		{
			OutWorldEnd = CoverHit.ImpactPoint;
		}
	}

	if (BeamMesh != nullptr)
	{
		if (BeamEffectMID != nullptr)
		{
			BeamEffectMID->SetVectorParameterValue(TEXT("EmissiveColor"), BeamColor);
			BeamEffectMID->SetScalarParameterValue(TEXT("GlowIntensity"), GlowStrength);
			BeamEffectMID->SetScalarParameterValue(TEXT("HitFlash"), 0.0f);
		}

		const FVector Span = OutWorldEnd - TraceStart;
		const float Length = FMath::Max(20.0f, Span.Size());
		const FVector MidPoint = (TraceStart + OutWorldEnd) * 0.5f;
		BeamMesh->SetWorldLocationAndRotation(MidPoint, Dir.Rotation());
		BeamMesh->SetWorldScale3D(FVector(Length / 100.0f, ThicknessScale, ThicknessScale));
		BeamMesh->SetVisibility(true);
	}
}

void AAscensionBossBase::SetHazardVisualsHidden()
{
	if (ActiveBeamAudioComp != nullptr)
	{
		ActiveBeamAudioComp->Stop();
		ActiveBeamAudioComp = nullptr;
	}
	if (ShockwaveRingMesh != nullptr)
	{
		ShockwaveRingMesh->SetVisibility(false);
	}
	if (BeamMesh != nullptr)
	{
		BeamMesh->SetVisibility(false);
	}
}

void AAscensionBossBase::SetTopCoreExposed(bool bExposed)
{
	bTopCoreExposed = bExposed;

	if (TopCoreMesh != nullptr)
	{
		TopCoreMesh->SetVisibility(bExposed);
		TopCoreMesh->SetCollisionEnabled(bExposed ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	if (!bExposed)
	{
		PetalOpenAlpha = 0.0f;
		if (TopCoreMesh != nullptr)
		{
			TopCoreMesh->SetRelativeLocation(TopCoreClosedRelLocation);
		}
	}
}

void AAscensionBossBase::ApplyPhaseTransitionPushback()
{
	AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (PlayerChar == nullptr || PlayerChar->IsDead())
	{
		return;
	}

	const FVector Delta = PlayerChar->GetActorLocation() - GetActorLocation();
	if (Delta.Size2D() <= PhaseTransitionPushbackRadius)
	{
		FVector PushDir = Delta.GetSafeNormal2D();
		if (PushDir.IsNearlyZero())
		{
			PushDir = FVector::ForwardVector;
		}
		const FVector LaunchVel = PushDir * PhaseTransitionPushbackImpulse + FVector(0.0f, 0.0f, 340.0f);
		PlayerChar->LaunchCharacter(LaunchVel, true, true);
	}
}

void AAscensionBossBase::SpawnPhase2Drones(int32 CountToSpawn)
{
	UWorld* World = GetWorld();
	if (World == nullptr || DroneSpawnClass == nullptr || CurrentState == EBossState::Defeated || CurrentState == EBossState::Dormant)
	{
		return;
	}

	World->GetTimerManager().ClearTimer(DroneReplenishTimerHandle);

	const FVector BossLoc = GetActorLocation();
	const FRotator BossRot = GetActorRotation();
	const int32 DesiredCount = FMath::Clamp(CountToSpawn, 1, FMath::Max(1, Phase2DroneOffsets.Num()));

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	for (int32 i = 0; i < DesiredCount; ++i)
	{
		const FVector LocalOffset = Phase2DroneOffsets.IsValidIndex(i)
			? Phase2DroneOffsets[i]
			: FVector(450.0f, (i - 1) * 480.0f, 440.0f);
		const FVector SpawnLoc = BossLoc + BossRot.RotateVector(LocalOffset);

		if (ASkyDroneEnemy* NewDrone = World->SpawnActor<ASkyDroneEnemy>(DroneSpawnClass, SpawnLoc, BossRot, SpawnParams))
		{
			NewDrone->bAutoRespawn = false;
			NewDrone->bDestroyOnPlayerRespawnIfNonRespawning = true;
			NewDrone->HoverPhaseOffset = static_cast<float>(i) * 1.4f;
			NewDrone->OnDroneDestroyed.AddUniqueDynamic(this, &AAscensionBossBase::HandleSpawnedDroneDestroyed);
			SpawnedDrones.Add(NewDrone);
		}
	}
}

void AAscensionBossBase::HandleSpawnedDroneDestroyed(ASkyDroneEnemy* DestroyedDrone)
{
	SpawnedDrones.RemoveAll([DestroyedDrone](const TWeakObjectPtr<ASkyDroneEnemy>& Ptr)
	{
		const ASkyDroneEnemy* Drone = Ptr.Get();
		return Drone == nullptr || Drone == DestroyedDrone || Drone->IsDead() || Drone->IsActorBeingDestroyed();
	});

	if (CurrentPhase >= 2 && IsEncounterActive() && SpawnedDrones.Num() == 0)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(DroneReplenishTimerHandle);
			World->GetTimerManager().SetTimer(
				DroneReplenishTimerHandle,
				this,
				&AAscensionBossBase::TryReplenishDrones,
				FMath::Max(1.0f, DroneReplenishInterval),
				false);
		}
	}
}

void AAscensionBossBase::TryReplenishDrones()
{
	if (CurrentPhase >= 2 && IsEncounterActive() && SpawnedDrones.Num() == 0)
	{
		SpawnPhase2Drones(FMath::Max(1, Phase2DroneOffsets.Num()));
	}
}

void AAscensionBossBase::CleanupAddsAndHazards()
{
	SetHazardVisualsHidden();

	if (ActiveIntroAudioComp != nullptr)
	{
		ActiveIntroAudioComp->Stop();
		ActiveIntroAudioComp = nullptr;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DroneReplenishTimerHandle);
	}

	for (const TWeakObjectPtr<ASkyDroneEnemy>& DronePtr : SpawnedDrones)
	{
		if (ASkyDroneEnemy* Drone = DronePtr.Get())
		{
			Drone->OnDroneDestroyed.RemoveDynamic(this, &AAscensionBossBase::HandleSpawnedDroneDestroyed);
			if (IsValid(Drone) && !Drone->IsActorBeingDestroyed())
			{
				Drone->Destroy();
			}
		}
	}
	SpawnedDrones.Reset();
}

void AAscensionBossBase::HandleBossDefeated()
{
	if (CurrentState == EBossState::Defeated)
	{
		return;
	}

	CurrentHealth = 0.0f;
	CurrentState = EBossState::Defeated;
	Tags.AddUnique(FName(TEXT("Dead")));

	if (CombatTargetComp != nullptr)
	{
		CombatTargetComp->MarkDead(true);
		CombatTargetComp->bCanBeGrappled = false;
	}

	CleanupAddsAndHazards();

	SetActorEnableCollision(false);
	DefeatElapsed = 0.0f;
	DefeatExplosionStage = 0;
	if (ThrusterPlumeComp != nullptr)
	{
		ThrusterPlumeComp->Deactivate();
	}

	UpdateDynamicMaterials(0.0f);

	UWorld* World = GetWorld();
	const FVector BossLoc = GetActorLocation();
	if (World != nullptr)
	{
		AAscensionStylizedFXActor::SpawnExpandingRing(
			World,
			BossLoc + FVector(0.0f, 0.0f, 200.0f),
			FRotator::ZeroRotator,
			FLinearColor(1.0f, 0.65f, 0.16f, 1.0f),
			32.0f,
			380.0f,
			14.0f,
			0.45f);
		if (DefeatVFX != nullptr)
		{
			UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, DefeatVFX.Get(), BossLoc + FVector(0.0f, 0.0f, 200.0f), FRotator::ZeroRotator, FVector(1.4f));
		}
		if (DefeatSFX != nullptr)
		{
			UGameplayStatics::PlaySoundAtLocation(this, DefeatSFX.Get(), BossLoc, 1.2f, 0.85f);
		}
		if (VictoryFanfareSFX != nullptr)
		{
			UGameplayStatics::PlaySound2D(this, VictoryFanfareSFX.Get(), 0.72f, 1.0f);
		}
	}

	if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		PlayerChar->LockCompletedRunTime();
		PlayerChar->SetBossCinematicState(false, nullptr);
	}

	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
		{
			HUD->SetCinematicRevealMode(false);
			HUD->ClearTrackedBoss();
			HUD->SetDemoComplete(true);
		}
	}

	if (UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this))
	{
		Cloud->NotifyBossDefeated(BossDisplayName.ToString());
	}

	OnBossDefeated.Broadcast();
}

void AAscensionBossBase::HandlePlayerRespawned()
{
	if (CurrentState == EBossState::Defeated)
	{
		ResetBossForFullReplay();
	}
	else
	{
		ResetBoss();
	}
}

void AAscensionBossBase::UpdateDynamicMaterials(float DeltaTime)
{
	if (HitFlashRemaining > 0.0f)
	{
		HitFlashRemaining = FMath::Max(0.0f, HitFlashRemaining - DeltaTime);
	}

	const float FlashAlpha = HitFlashDuration > KINDA_SMALL_NUMBER
		? FMath::Clamp(HitFlashRemaining / HitFlashDuration, 0.0f, 1.0f)
		: 0.0f;

	float IntroGlowFactor = 1.0f;
	if (CurrentState == EBossState::Dormant)
	{
		IntroGlowFactor = 0.05f;
	}
	else if (CurrentState == EBossState::IntroReveal)
	{
		const float RevealAlpha = FMath::Clamp(StateElapsed / FMath::Max(0.8f, IntroRevealDuration), 0.0f, 1.0f);
		IntroGlowFactor = FMath::Lerp(0.08f, 1.45f, FMath::InterpEaseIn(0.0f, 1.0f, RevealAlpha, 2.0f));
	}

	if (FlankWeakPointMID != nullptr)
	{
		const float FlankGlow = (CurrentState == EBossState::Defeated)
			? 0.15f
			: (WeakPointGlowIntensity * IntroGlowFactor + FlashAlpha * 1.4f);
		FlankWeakPointMID->SetVectorParameterValue(TEXT("EmissiveColor"), FLinearColor(1.0f, 0.56f, 0.10f, 1.0f));
		FlankWeakPointMID->SetScalarParameterValue(TEXT("GlowIntensity"), FlankGlow);
		FlankWeakPointMID->SetScalarParameterValue(TEXT("HitFlash"), FlashAlpha);
	}

	if (TopCoreMID != nullptr)
	{
		const float CoreGlow = (CurrentState == EBossState::Defeated || !bTopCoreExposed)
			? 0.15f
			: (WeakPointGlowIntensity * 1.15f + FlashAlpha * 1.6f);
		TopCoreMID->SetVectorParameterValue(TEXT("EmissiveColor"), FLinearColor(0.22f, 0.92f, 1.0f, 1.0f));
		TopCoreMID->SetScalarParameterValue(TEXT("GlowIntensity"), CoreGlow);
		TopCoreMID->SetScalarParameterValue(TEXT("HitFlash"), FlashAlpha);
	}

	if (VisorOpticMID != nullptr)
	{
		float OpticGlow = 0.06f;
		if (CurrentState == EBossState::IntroReveal)
		{
			const float RevealAlpha = FMath::Clamp(StateElapsed / FMath::Max(0.8f, IntroRevealDuration), 0.0f, 1.0f);
			OpticGlow = RevealAlpha < 0.45f ? 0.10f : FMath::Lerp(0.15f, 2.5f, (RevealAlpha - 0.45f) / 0.55f);
		}
		else if (CurrentState == EBossState::Defeated)
		{
			OpticGlow = (DefeatElapsed < 1.1f) ? (FMath::Abs(FMath::Sin(DefeatElapsed * 28.0f)) * 1.2f) : 0.02f;
		}
		else if (CurrentState != EBossState::Dormant)
		{
			OpticGlow = (CurrentPhase >= 2 ? 2.35f : 1.95f) + FlashAlpha * 1.2f;
		}
		const FLinearColor VisorColor = (CurrentPhase >= 2)
			? FLinearColor(1.0f, 0.22f, 0.08f, 1.0f)
			: FLinearColor(1.0f, 0.45f, 0.10f, 1.0f);
		VisorOpticMID->SetVectorParameterValue(TEXT("EmissiveColor"), VisorColor);
		VisorOpticMID->SetScalarParameterValue(TEXT("GlowIntensity"), OpticGlow);
		VisorOpticMID->SetScalarParameterValue(TEXT("HitFlash"), FlashAlpha);
	}
}

void AAscensionBossBase::UpdateArticulatedPose(float DeltaTime)
{
	HitFlinchPitch = FMath::FInterpTo(HitFlinchPitch, 0.0f, DeltaTime, 12.0f);
	HitFlinchYaw = FMath::FInterpTo(HitFlinchYaw, 0.0f, DeltaTime, 12.0f);
	if (HitShudderRemaining > 0.0f)
	{
		HitShudderRemaining = FMath::Max(0.0f, HitShudderRemaining - DeltaTime);
	}

	// Spin flank reactor turbines & Phase 2 top core crystal
	const float TurbineSpeed = (CurrentState == EBossState::Dormant || CurrentState == EBossState::Defeated)
		? 15.0f
		: (CurrentPhase >= 2 ? 320.0f : 175.0f);
	if (LeftFlankWeakPointMesh != nullptr)
	{
		LeftFlankWeakPointMesh->AddLocalRotation(FRotator(TurbineSpeed * DeltaTime, 0.0f, 0.0f));
	}
	if (RightFlankWeakPointMesh != nullptr)
	{
		RightFlankWeakPointMesh->AddLocalRotation(FRotator(-TurbineSpeed * DeltaTime, 0.0f, 0.0f));
	}
	if (TopCoreMesh != nullptr && bTopCoreExposed && CurrentState != EBossState::Defeated)
	{
		TopCoreMesh->AddLocalRotation(FRotator(45.0f * DeltaTime, 140.0f * DeltaTime, 25.0f * DeltaTime));
	}

	// Smoothly hinge 4 Top Carapace Armor Petals open in Phase 2
	const float TargetPetalAlpha = bTopCoreExposed ? 1.0f : 0.0f;
	PetalOpenAlpha = FMath::FInterpTo(PetalOpenAlpha, TargetPetalAlpha, DeltaTime, 5.2f);
	const float PetalHingePitch = FMath::Lerp(0.0f, -78.0f, FMath::InterpEaseInOut(0.0f, 1.0f, PetalOpenAlpha, 2.0f));
	USceneComponent* PetalPivots[4] = {
		TopPetalPivot_0.Get(),
		TopPetalPivot_1.Get(),
		TopPetalPivot_2.Get(),
		TopPetalPivot_3.Get()
	};
	for (int32 i = 0; i < 4; ++i)
	{
		if (PetalPivots[i] != nullptr)
		{
			const float YawDeg = static_cast<float>(i) * 90.0f;
			PetalPivots[i]->SetRelativeRotation(FRotator(PetalHingePitch, YawDeg, 0.0f));
		}
	}
	if (TopCoreMesh != nullptr && bTopCoreExposed)
	{
		const FVector DesiredCoreLoc = FMath::Lerp(TopCoreClosedRelLocation, TopCoreOpenRelLocation, PetalOpenAlpha)
			+ FVector(0.0f, 0.0f, FMath::Sin(AnimClock * 3.2f) * 6.0f);
		TopCoreMesh->SetRelativeLocation(DesiredCoreLoc);
	}

	// Head / Visor tracks player pitch & subtle local yaw offset
	if (HeadVisorPivot != nullptr && RotatingBodyPivot != nullptr)
	{
		FRotator TargetHeadRot = FRotator::ZeroRotator;
		if (CurrentState == EBossState::Dormant)
		{
			TargetHeadRot = FRotator(-24.0f, 0.0f, 0.0f);
		}
		else if (CurrentState == EBossState::Defeated)
		{
			TargetHeadRot = FRotator(-38.0f, 12.0f, -14.0f);
		}
		else if (const AActor* PlayerActor = UGameplayStatics::GetPlayerCharacter(this, 0))
		{
			const FVector ToPlayer = PlayerActor->GetActorLocation() - HeadVisorPivot->GetComponentLocation();
			if (!ToPlayer.IsNearlyZero())
			{
				const FRotator WorldLook = ToPlayer.Rotation();
				const FRotator BodyWorld = RotatingBodyPivot->GetComponentRotation();
				TargetHeadRot.Pitch = FMath::Clamp(FRotator::NormalizeAxis(WorldLook.Pitch), -32.0f, 26.0f);
				TargetHeadRot.Yaw = FMath::Clamp(FRotator::NormalizeAxis(WorldLook.Yaw - BodyWorld.Yaw), -35.0f, 35.0f);
			}
		}
		HeadVisorPivot->SetRelativeRotation(FMath::RInterpTo(HeadVisorPivot->GetRelativeRotation(), TargetHeadRot, DeltaTime, 7.5f));
	}

	// Compute target state keyframe pose for Torso, HoverZ, Left/Right Shoulders & Forearms
	FRotator TargetLeftShoulder = FRotator::ZeroRotator;
	FRotator TargetRightShoulder = FRotator::ZeroRotator;
	FRotator TargetLeftForearm = FRotator::ZeroRotator;
	FRotator TargetRightForearm = FRotator::ZeroRotator;
	FRotator TargetTorsoRot = FRotator::ZeroRotator;
	float TargetHoverZ = 0.0f;
	float InterpSpeed = 8.5f;

	switch (CurrentState)
	{
	case EBossState::Dormant:
		TargetLeftShoulder = FRotator(-22.0f, 28.0f, 18.0f);
		TargetRightShoulder = FRotator(-22.0f, -28.0f, -18.0f);
		TargetLeftForearm = FRotator(-35.0f, 32.0f, 0.0f);
		TargetRightForearm = FRotator(-35.0f, -32.0f, 0.0f);
		TargetTorsoRot = FRotator(-10.0f, 0.0f, 0.0f);
		break;

	case EBossState::IntroReveal:
	{
		const float Alpha = FMath::Clamp(StateElapsed / FMath::Max(0.8f, IntroRevealDuration), 0.0f, 1.0f);
		if (Alpha < 0.55f)
		{
			// Rising folded posture
			TargetLeftShoulder = FRotator(-24.0f, 32.0f, 20.0f);
			TargetRightShoulder = FRotator(-24.0f, -32.0f, -20.0f);
			TargetLeftForearm = FRotator(-42.0f, 38.0f, 0.0f);
			TargetRightForearm = FRotator(-42.0f, -38.0f, 0.0f);
			TargetTorsoRot = FRotator(-12.0f, FMath::Sin(Alpha * PI * 2.0f) * 14.0f, 0.0f);
		}
		else if (Alpha < 0.78f)
		{
			// Power-up coil inward
			TargetLeftShoulder = FRotator(14.0f, 24.0f, 15.0f);
			TargetRightShoulder = FRotator(14.0f, -24.0f, -15.0f);
			TargetLeftForearm = FRotator(28.0f, 44.0f, 0.0f);
			TargetRightForearm = FRotator(28.0f, -44.0f, 0.0f);
			TargetTorsoRot = FRotator(6.0f, -12.0f, 0.0f);
			InterpSpeed = 10.0f;
		}
		else
		{
			// Slam unfold heroic roar pose!
			TargetLeftShoulder = FRotator(18.0f, -34.0f, -24.0f);
			TargetRightShoulder = FRotator(18.0f, 34.0f, 24.0f);
			TargetLeftForearm = FRotator(-18.0f, -26.0f, -12.0f);
			TargetRightForearm = FRotator(-18.0f, 26.0f, 12.0f);
			TargetTorsoRot = FRotator(10.0f, 0.0f, 0.0f);
			InterpSpeed = 16.0f;
		}
		break;
	}

	case EBossState::IdleRecover:
	{
		const float Breath = FMath::Sin(AnimClock * 2.2f);
		TargetHoverZ = Breath * 14.0f;
		TargetTorsoRot = FRotator(-5.0f + Breath * 2.0f, 0.0f, FMath::Cos(AnimClock * 1.4f) * 2.0f);
		TargetLeftShoulder = FRotator(Breath * 4.0f, -8.0f, -6.0f);
		TargetRightShoulder = FRotator(Breath * 4.0f, 8.0f, 6.0f);
		TargetLeftForearm = FRotator(8.0f + Breath * 5.0f, 10.0f, 0.0f);
		TargetRightForearm = FRotator(8.0f + Breath * 5.0f, -10.0f, 0.0f);
		InterpSpeed = 6.5f;
		break;
	}

	case EBossState::TelegraphShockwave:
	{
		// Pull both heavy forearm cannons high overhead while rising
		TargetHoverZ = 48.0f;
		TargetTorsoRot = FRotator(14.0f, 0.0f, 0.0f);
		TargetLeftShoulder = FRotator(64.0f, -16.0f, -22.0f);
		TargetRightShoulder = FRotator(64.0f, 16.0f, 22.0f);
		TargetLeftForearm = FRotator(42.0f, 18.0f, 0.0f);
		TargetRightForearm = FRotator(42.0f, -18.0f, 0.0f);
		InterpSpeed = 11.0f;
		break;
	}

	case EBossState::ShockwaveActive:
	{
		// Violent dual forearm slam downward onto pedestal, then settle
		const float SlamSettle = FMath::Clamp(StateElapsed / 0.55f, 0.0f, 1.0f);
		TargetHoverZ = FMath::Lerp(-32.0f, -6.0f, SlamSettle);
		TargetTorsoRot = FRotator(FMath::Lerp(-20.0f, -6.0f, SlamSettle), 0.0f, 0.0f);
		TargetLeftShoulder = FRotator(FMath::Lerp(-44.0f, -12.0f, SlamSettle), -10.0f, -10.0f);
		TargetRightShoulder = FRotator(FMath::Lerp(-44.0f, -12.0f, SlamSettle), 10.0f, 10.0f);
		TargetLeftForearm = FRotator(FMath::Lerp(-36.0f, -8.0f, SlamSettle), 12.0f, 0.0f);
		TargetRightForearm = FRotator(FMath::Lerp(-36.0f, -8.0f, SlamSettle), -12.0f, 0.0f);
		InterpSpeed = 20.0f;
		break;
	}

	case EBossState::TelegraphBeam:
	{
		// Lock torso, raise Right Cannon Arm horizontally aiming forward, brace Left Arm back
		TargetHoverZ = 10.0f;
		TargetTorsoRot = FRotator(-3.0f, -12.0f, 4.0f);
		TargetRightShoulder = FRotator(14.0f, 8.0f, 10.0f);
		TargetRightForearm = FRotator(12.0f, 10.0f, 0.0f);
		TargetLeftShoulder = FRotator(-18.0f, -24.0f, -16.0f);
		TargetLeftForearm = FRotator(-22.0f, -18.0f, 0.0f);
		InterpSpeed = 11.5f;
		break;
	}

	case EBossState::BeamSweepActive:
	{
		const float RecoilVib = FMath::Sin(AnimClock * 46.0f) * 2.2f;
		TargetHoverZ = 8.0f;
		TargetTorsoRot = FRotator(-4.0f + RecoilVib * 0.4f, -8.0f, 3.0f);
		TargetRightShoulder = FRotator(16.0f + RecoilVib, 4.0f, 12.0f);
		TargetRightForearm = FRotator(14.0f + RecoilVib, 6.0f, 0.0f);
		TargetLeftShoulder = FRotator(-22.0f, -30.0f, -18.0f);
		TargetLeftForearm = FRotator(-24.0f, -20.0f, 0.0f);
		InterpSpeed = 15.0f;
		break;
	}

	case EBossState::PhaseTransition:
	{
		const float Alpha = FMath::Clamp(StateElapsed / FMath::Max(0.4f, PhaseTransitionDuration), 0.0f, 1.0f);
		if (Alpha < 0.38f)
		{
			// High lift & chest clutch
			TargetHoverZ = 68.0f;
			TargetTorsoRot = FRotator(-14.0f, 0.0f, 0.0f);
			TargetLeftShoulder = FRotator(18.0f, 38.0f, 22.0f);
			TargetRightShoulder = FRotator(18.0f, -38.0f, -22.0f);
			TargetLeftForearm = FRotator(32.0f, 48.0f, 0.0f);
			TargetRightForearm = FRotator(32.0f, -48.0f, 0.0f);
			InterpSpeed = 12.0f;
		}
		else
		{
			// Protective blast & arms beckon outward as 4 petals open and 3 drones warp in
			TargetHoverZ = 42.0f;
			TargetTorsoRot = FRotator(14.0f, 0.0f, 0.0f);
			TargetLeftShoulder = FRotator(28.0f, -42.0f, -28.0f);
			TargetRightShoulder = FRotator(28.0f, 42.0f, 28.0f);
			TargetLeftForearm = FRotator(14.0f, -32.0f, -15.0f);
			TargetRightForearm = FRotator(14.0f, 32.0f, 15.0f);
			InterpSpeed = 16.0f;
		}
		break;
	}

	case EBossState::Defeated:
	{
		const float CollapseAlpha = FMath::Clamp(DefeatElapsed / 1.35f, 0.0f, 1.0f);
		const float Jitter = (1.0f - CollapseAlpha) * FMath::Sin(DefeatElapsed * 55.0f) * 7.5f;
		TargetHoverZ = FMath::Lerp(0.0f, -68.0f, FMath::InterpEaseIn(0.0f, 1.0f, CollapseAlpha, 2.0f));
		TargetTorsoRot = FRotator(FMath::Lerp(4.0f, -32.0f, CollapseAlpha) + Jitter, Jitter * 0.8f, FMath::Lerp(0.0f, 11.0f, CollapseAlpha));
		TargetLeftShoulder = FRotator(FMath::Lerp(0.0f, -48.0f, CollapseAlpha), -10.0f, -8.0f);
		TargetRightShoulder = FRotator(FMath::Lerp(0.0f, -52.0f, CollapseAlpha), 10.0f, 8.0f);
		TargetLeftForearm = FRotator(FMath::Lerp(0.0f, -44.0f, CollapseAlpha), 0.0f, 0.0f);
		TargetRightForearm = FRotator(FMath::Lerp(0.0f, -46.0f, CollapseAlpha), 0.0f, 0.0f);
		InterpSpeed = 9.5f;
		break;
	}
	}

	SmoothedLeftShoulderRot = FMath::RInterpTo(SmoothedLeftShoulderRot, TargetLeftShoulder, DeltaTime, InterpSpeed);
	SmoothedRightShoulderRot = FMath::RInterpTo(SmoothedRightShoulderRot, TargetRightShoulder, DeltaTime, InterpSpeed);
	SmoothedLeftForearmRot = FMath::RInterpTo(SmoothedLeftForearmRot, TargetLeftForearm, DeltaTime, InterpSpeed);
	SmoothedRightForearmRot = FMath::RInterpTo(SmoothedRightForearmRot, TargetRightForearm, DeltaTime, InterpSpeed);
	SmoothedTorsoPoseRot = FMath::RInterpTo(SmoothedTorsoPoseRot, TargetTorsoRot, DeltaTime, InterpSpeed);
	SmoothedBodyHoverZ = FMath::FInterpTo(SmoothedBodyHoverZ, TargetHoverZ, DeltaTime, InterpSpeed);

	const FVector ShudderOffset = (HitShudderRemaining > 0.0f)
		? FVector(FMath::RandRange(-3.5f, 3.5f), FMath::RandRange(-3.5f, 3.5f), 0.0f)
		: FVector::ZeroVector;
	const FRotator FlinchRot(HitFlinchPitch, HitFlinchYaw, 0.0f);

	if (RotatingBodyPivot != nullptr && CurrentState != EBossState::Dormant && CurrentState != EBossState::IntroReveal)
	{
		RotatingBodyPivot->SetRelativeLocation(FVector(0.0f, 0.0f, SmoothedBodyHoverZ) + ShudderOffset);
	}
	if (TorsoArmorMesh != nullptr)
	{
		TorsoArmorMesh->SetRelativeRotation(SmoothedTorsoPoseRot + FlinchRot);
	}
	if (LeftShoulderPivot != nullptr)
	{
		LeftShoulderPivot->SetRelativeRotation(SmoothedLeftShoulderRot + FlinchRot * 0.5f);
	}
	if (RightShoulderPivot != nullptr)
	{
		RightShoulderPivot->SetRelativeRotation(SmoothedRightShoulderRot + FlinchRot * 0.5f);
	}
	if (LeftForearmPivot != nullptr)
	{
		LeftForearmPivot->SetRelativeRotation(SmoothedLeftForearmRot);
	}
	if (RightForearmPivot != nullptr)
	{
		RightForearmPivot->SetRelativeRotation(SmoothedRightForearmRot);
	}
}

void AAscensionBossBase::PushBossHUDStatus() const
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	AAscensionHUD* HUD = PC != nullptr ? Cast<AAscensionHUD>(PC->GetHUD()) : nullptr;
	if (HUD == nullptr || CurrentState == EBossState::Dormant || CurrentState == EBossState::IntroReveal || CurrentState == EBossState::Defeated)
	{
		return;
	}

	FText StatusText = NSLOCTEXT("Ascension", "BossStatusDefault", "FLANK WEAK POINTS");
	switch (CurrentState)
	{
	case EBossState::TelegraphShockwave:
	case EBossState::ShockwaveActive:
		StatusText = NSLOCTEXT("Ascension", "BossStatusShockwave", "SHOCKWAVE - JUMP OR WALL RUN");
		break;
	case EBossState::TelegraphBeam:
	case EBossState::BeamSweepActive:
		StatusText = NSLOCTEXT("Ascension", "BossStatusBeam", "BEAM SWEEP - SLIDE OR TAKE COVER");
		break;
	case EBossState::PhaseTransition:
		StatusText = NSLOCTEXT("Ascension", "BossStatusPhase2", "PHASE 2 - TOP CORE EXPOSED");
		break;
	default:
		if (CurrentPhase >= 2)
		{
			StatusText = NSLOCTEXT("Ascension", "BossStatusCoreOpen", "TOP CORE EXPOSED");
		}
		break;
	}

	HUD->UpdateBossHealth(CurrentHealth, MaxHealth, CurrentPhase, StatusText);
}
