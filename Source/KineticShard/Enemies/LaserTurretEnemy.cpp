#include "Enemies/LaserTurretEnemy.h"
#include "Core/KineticTrace.h"
#include "Core/KineticTuning.h"
#include "FX/KineticFX.h"
#include "Player/KineticCharacter.h"
#include "Player/KineticMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"

ALaserTurretEnemy::ALaserTurretEnemy()
{
	EnemyType = EEnemyType::Turret;
	GetCapsuleComponent()->InitCapsuleSize(50.f, 90.f);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->MaxWalkSpeed = 0.f;
		Move->bCanWalkOffLedges = false;
	}
	BaseAccentStrength = 12.f;
}

void ALaserTurretEnemy::BeginPlay()
{
	Super::BeginPlay();
	FloorZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	SetHighBeam(bHighBeam);
	Yaw = GetActorRotation().Yaw;
	if (IsValid(Head))
	{
		Head->SetRelativeLocation(FVector(0.f, 0.f, BeamHeight - 90.f));
	}
}

void ALaserTurretEnemy::BuildVisual()
{
	Head = NewObject<USceneComponent>(this);
	Head->SetupAttachment(VisualRoot);
	Head->RegisterComponent();

	if (UStaticMesh* EnemyAsset = KineticVisuals::GetAssetMesh(TEXT("SM_Enemy_LaserTurret")))
	{
		TurretBody = KineticVisuals::AddStaticMesh(this, VisualRoot, EnemyAsset,
			FVector(0.f, 0.f, -90.f), FVector(1.f, 1.f, bHighBeam ? 1.32f : 0.88f), FRotator(0.f, -90.f, 0.f), false, true);
		if (TurretBody)
		{
			FCyberMaterialOverrides Ov;
			Ov.ArmorPlate = BodyMID;
			Ov.EmissiveDefault = AccentMID;
			KineticVisuals::ApplyCyberMaterials(TurretBody, this, Ov);
		}
	}
	else
	{
		// Heavy base fallback, thin column, rotating emitter head at beam height, glowing core on top.
		KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Cylinder, FVector(0.f, 0.f, -80.f), FVector(1.1f, 1.1f, 0.2f), FRotator::ZeroRotator, DarkMID, false, true);
		AddBodyPart(EKineticShape::Cylinder, FVector(0.f, 0.f, 0.f), FVector(0.3f, 0.3f, 1.6f), FRotator::ZeroRotator, false);
		AddBodyPart(EKineticShape::Cylinder, FVector(0.f, 0.f, -66.f), FVector(1.15f, 1.15f, 0.03f), FRotator::ZeroRotator, true);
		AddBodyPart(EKineticShape::Sphere, FVector(0.f, 0.f, 95.f), FVector(0.55f), FRotator::ZeroRotator, true);
		KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Cylinder, FVector(0.f, 0.f, 95.f), FVector(0.75f, 0.75f, 0.05f), FRotator::ZeroRotator, DarkMID, false, true);

		AddBodyPart(EKineticShape::Cube, FVector(20.f, 0.f, 0.f), FVector(0.6f, 0.36f, 0.22f), FRotator::ZeroRotator, false, Head);
		AddBodyPart(EKineticShape::Cube, FVector(52.f, 0.f, 0.f), FVector(0.06f, 0.2f, 0.12f), FRotator::ZeroRotator, true, Head);
	}

	BeamMID = KineticVisuals::MakeAdditive(this, KineticPalette::Turret, 2.5f, 0.6f);
	BeamCoreMID = KineticVisuals::MakeGlow(this, FLinearColor(1.f, 0.5f, 0.45f), 12.f);
	BeamGlow = KineticVisuals::AddPart(this, Head, EKineticShape::Cube, FVector(55.f + KineticTuning::TurretBeamLength * 0.5f, 0.f, 0.f), FVector(KineticTuning::TurretBeamLength / 100.f, 0.08f, 0.08f), FRotator::ZeroRotator, BeamMID, false, false);
	BeamCore = KineticVisuals::AddPart(this, Head, EKineticShape::Cube, FVector(55.f + KineticTuning::TurretBeamLength * 0.5f, 0.f, 0.f), FVector(KineticTuning::TurretBeamLength / 100.f, 0.025f, 0.025f), FRotator::ZeroRotator, BeamCoreMID, false, false);
}

FVector ALaserTurretEnemy::GetAimPoint() const
{
	return GetActorLocation() + FVector(0.f, 0.f, 95.f);
}

void ALaserTurretEnemy::OnStunned()
{
	if (IsValid(BeamGlow)) { BeamGlow->SetVisibility(false); }
	if (IsValid(BeamCore)) { BeamCore->SetVisibility(false); }
}

bool ALaserTurretEnemy::BeamHitsPlayer(const AKineticCharacter* Player, const FVector& A, const FVector& B, float HalfThickness)
{
	if (!IsValid(Player) || !Player->IsAlive() || Player->IsInvulnerable())
	{
		return false;
	}
	const UCapsuleComponent* Cap = Player->GetCapsuleComponent();
	const float Half = Cap ? Cap->GetScaledCapsuleHalfHeight() : 88.f;
	const float Radius = Cap ? Cap->GetScaledCapsuleRadius() : 34.f;
	const FVector P = Player->GetActorLocation();
	const float Feet = P.Z - Half;
	const UKineticMovementComponent* Move = Player->GetKineticMovement();
	const float Top = Feet + ((Move && Move->IsSliding()) ? KineticTuning::PlayerSlideHeight : Half * 2.f);
	const float BeamZ = (A.Z + B.Z) * 0.5f;
	if (BeamZ + HalfThickness < Feet || BeamZ - HalfThickness > Top)
	{
		return false;
	}
	const float D = KineticTrace::PointSegmentDistance(FVector(P.X, P.Y, 0.f), FVector(A.X, A.Y, 0.f), FVector(B.X, B.Y, 0.f));
	return D < Radius + HalfThickness;
}

void ALaserTurretEnemy::TickAI(float DeltaSeconds, AKineticCharacter* Player)
{
	Age += DeltaSeconds;
	Yaw = FRotator::NormalizeAxis(Yaw + KineticTuning::TurretSweepDegPerSec * SpeedScale * DeltaSeconds);
	if (IsValid(Head))
	{
		Head->SetWorldRotation(FRotator(0.f, Yaw, 0.f));
	}
	if (IsValid(TurretBody))
	{
		TurretBody->SetWorldRotation(FRotator(0.f, Yaw - 90.f, 0.f));
	}
	if (IsValid(BeamGlow)) { BeamGlow->SetVisibility(true); }
	if (IsValid(BeamCore)) { BeamCore->SetVisibility(true); }

	const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
	const FVector A = FVector(GetActorLocation().X, GetActorLocation().Y, FloorZ + BeamHeight) + Dir * 55.f;
	FVector B = A + Dir * KineticTuning::TurretBeamLength;
	const float Clear = KineticTrace::ClearDistance(GetWorld(), A, B);
	B = A + Dir * Clear;
	// Clip the visual beam to the first wall.
	const float Len = FMath::Max(1.f, Clear);
	if (IsValid(BeamGlow))
	{
		BeamGlow->SetRelativeLocation(FVector(55.f + Len * 0.5f, 0.f, 0.f));
		BeamGlow->SetRelativeScale3D(FVector(Len / 100.f, 0.08f, 0.08f));
	}
	if (IsValid(BeamCore))
	{
		BeamCore->SetRelativeLocation(FVector(55.f + Len * 0.5f, 0.f, 0.f));
		BeamCore->SetRelativeScale3D(FVector(Len / 100.f, 0.025f, 0.025f));
	}
	const bool bArmed = Age > KineticTuning::TurretWarmup;
	KineticVisuals::SetOpacity(BeamMID, bArmed ? 0.6f + 0.15f * FMath::Sin(Age * 30.f) : 0.15f);
	bTelegraphing = bArmed;
	if (bArmed && BeamHitsPlayer(Player, A, B, KineticTuning::TurretBeamHalfThickness))
	{
		AKineticFX::SpawnSpark(GetWorld(), Player->GetActorLocation(), KineticPalette::Turret, 1.4f);
		Player->Kill(GetAimPoint(), EKillSource::Katana, bHighBeam ? TEXT("LASER TURRET  (SLIDE UNDER THE HIGH BEAM)") : TEXT("LASER TURRET  (JUMP OVER THE LOW BEAM)"));
	}
}

void ALaserTurretEnemy::SetHighBeam(bool bHigh)
{
	bHighBeam = bHigh;
	BeamHeight = bHighBeam ? KineticTuning::TurretHighBeamHeight : KineticTuning::TurretLowBeamHeight;
	if (IsValid(Head))
	{
		Head->SetRelativeLocation(FVector(0.f, 0.f, BeamHeight - 90.f));
	}
	if (IsValid(TurretBody))
	{
		TurretBody->SetRelativeScale3D(FVector(1.f, 1.f, bHighBeam ? 1.32f : 0.88f));
	}
}
