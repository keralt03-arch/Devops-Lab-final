// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AscensionVFXHelper.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UNiagaraComponent;
class UNiagaraSystem;
class USceneComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EAscensionFXKind : uint8
{
	TracerStreak,
	EjectedShell,
	KatanaCrescent,
	ExpandingRing
};

/**
 * Lightweight, Lumen-safe (bAffectDynamicIndirectLighting = false) transient stylized FX actor
 * used alongside Niagara particle systems for razor-sharp bullet tracers, spinning brass shell casings,
 * curved diagonal katana slash arcs, and crisp expanding shockwave/latch/jump halos.
 */
UCLASS(NotPlaceable, Transient)
class ASCENSION_API AAscensionStylizedFXActor : public AActor
{
	GENERATED_BODY()

public:
	AAscensionStylizedFXActor();

	virtual void Tick(float DeltaTime) override;

	static void SpawnTracerStreak(
		UWorld* World,
		const FVector& Start,
		const FVector& End,
		const FLinearColor& Color = FLinearColor(1.0f, 0.72f, 0.22f, 1.0f),
		float Thickness = 2.4f,
		float Duration = 0.075f);

	static void SpawnEjectedShell(
		UWorld* World,
		const FVector& EjectLocation,
		const FRotator& EjectBasis);

	static void SpawnKatanaSlashArc(
		UWorld* World,
		const FVector& CenterLocation,
		const FRotator& SlashPlaneRotation,
		bool bLeftToRight,
		const FLinearColor& Color,
		float ArcRadius = 86.0f,
		float Duration = 0.18f);

	static void SpawnExpandingRing(
		UWorld* World,
		const FVector& Location,
		const FRotator& Rotation,
		const FLinearColor& Color,
		float StartRadius = 22.0f,
		float EndRadius = 145.0f,
		float RingHeight = 6.0f,
		float Duration = 0.26f);

private:
	void InitTracer(const FVector& InStart, const FVector& InEnd, const FLinearColor& InColor, float InThickness, float InDuration);
	void InitShell(const FVector& InLoc, const FRotator& InBasis);
	void InitSlashArc(const FVector& InCenter, const FRotator& InRot, bool bInLeftToRight, const FLinearColor& InColor, float InRadius, float InDuration);
	void InitRing(const FVector& InLoc, const FRotator& InRot, const FLinearColor& InColor, float InStartR, float InEndR, float InHeight, float InDuration);
	void ApplyGlowColor(const FLinearColor& InColor, float GlowStrength);

	UPROPERTY()
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> PrimaryMesh;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> SegmentedArcMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> EmissiveBaseMat;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FXMID;

	EAscensionFXKind Kind = EAscensionFXKind::TracerStreak;
	FLinearColor BaseColor = FLinearColor::White;
	FVector StartPoint = FVector::ZeroVector;
	FVector EndPoint = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	FRotator AngularVel = FRotator::ZeroRotator;
	float StartRadius = 20.0f;
	float EndRadius = 120.0f;
	float Thickness = 2.5f;
	float Elapsed = 0.0f;
	float Duration = 0.15f;
	bool bSlashLeftToRight = false;
};

/**
 * Runtime + Editor helper utilities for spawning Lumen-safe Niagara effects and configuring
 * duplicated Niagara System sprite materials from UE Python build scripts.
 */
UCLASS()
class ASCENSION_API UAscensionVFXLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Spawns a Niagara system guaranteed to have bAffectDynamicIndirectLighting = false and CastShadow = false. */
	UFUNCTION(BlueprintCallable, Category="Ascension|VFX", meta=(WorldContext="WorldContextObject"))
	static UNiagaraComponent* SpawnLumenSafeNiagaraAtLocation(
		const UObject* WorldContextObject,
		UNiagaraSystem* SystemTemplate,
		FVector Location,
		FRotator Rotation = FRotator::ZeroRotator,
		FVector Scale = FVector(1.0f, 1.0f, 1.0f),
		bool bAutoDestroy = true);

	UFUNCTION(BlueprintCallable, Category="Ascension|VFX")
	static UNiagaraComponent* SpawnLumenSafeNiagaraAttached(
		UNiagaraSystem* SystemTemplate,
		USceneComponent* AttachToComponent,
		FName AttachPointName = NAME_None,
		FVector Location = FVector::ZeroVector,
		FRotator Rotation = FRotator::ZeroRotator,
		FVector Scale = FVector(1.0f, 1.0f, 1.0f),
		bool bAutoDestroy = true);

	/** Assigns a custom Niagara sprite material across all sprite renderers in a NiagaraSystem asset (Editor-only). */
	UFUNCTION(BlueprintCallable, Category="Ascension|VFX|Editor")
	static bool ConfigureNiagaraSystemSpriteMaterial(UNiagaraSystem* System, UMaterialInterface* SpriteMaterial, bool bVelocityAligned = false);
};
