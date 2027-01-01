// Fill out your copyright notice in the Description page of Project Settings.


#include "CharacterBase.h"
#include "ZZZCharacterMovementComponent.h"
#include "TimelineRule/TimelineRuleManagerComponent.h"
#include "TimelineRule/TimelineRuleIDs.h"
#include "Components/DodgeChargeComponent.h"
#include "Components/MeleeTraceComponent.h"
#include "Components/CameraControlComponent.h"
#include "Components/LockOnPointComponent.h"
#include "Components/LockOnComponent.h"
#include "MotionWarpingComponent.h"
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Components/SphereComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"

// Sets default values
ACharacterBase::ACharacterBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UZZZCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
 	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	TimelineRuleManagerComponent = CreateDefaultSubobject<UTimelineRuleManagerComponent>(TEXT("TimelineRuleManager"));

	DodgeChargeComponent = CreateDefaultSubobject<UDodgeChargeComponent>(TEXT("DodgeCharge"));

	MotionWarpingComponent = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarping"));

	MeleeTraceComponent = CreateDefaultSubobject<UMeleeTraceComponent>(TEXT("MeleeTrace"));

	CameraControlComponent = CreateDefaultSubobject<UCameraControlComponent>(TEXT("CameraControl"));

	LockOnPointComponent = CreateDefaultSubobject<ULockOnPointComponent>(TEXT("LockOnPoint"));
	LockOnPointComponent->SetupAttachment(RootComponent);

	LockOnComponent = CreateDefaultSubobject<ULockOnComponent>(TEXT("LockOn"));



	//about movement

	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);

	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them

	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	

}

TArray<FGameplayAbilitySpecHandle> ACharacterBase::GrantAbilities(TArray<TSubclassOf<UGameplayAbility>> AbilitiesToGrant)
{
	if (!AbilitySystemComponent) {
		return TArray<FGameplayAbilitySpecHandle>();
	}
	TArray< FGameplayAbilitySpecHandle> GrantedHandles;
	for (TSubclassOf<UGameplayAbility> Ability : AbilitiesToGrant)
	{
		FGameplayAbilitySpecHandle SpecHandle = AbilitySystemComponent->GiveAbility(FGameplayAbilitySpec(Ability, 1, -1, this));
		GrantedHandles.AddUnique(SpecHandle);
	}
	SendAbilitiesChangedEvent();
	return GrantedHandles;
}

void ACharacterBase::RemoveAbilities(TArray<FGameplayAbilitySpecHandle> AbilityHandlesToRemove)
{
	if (!AbilitySystemComponent) {
		return;
	}
	for (FGameplayAbilitySpecHandle Handle : AbilityHandlesToRemove)
	{
		AbilitySystemComponent->ClearAbility(Handle);
	}
	SendAbilitiesChangedEvent();
}

void ACharacterBase::SendAbilitiesChangedEvent()
{
	FGameplayEventData EventData;
	EventData.EventTag = FGameplayTag::RequestGameplayTag(FName("Event.Abilities.Changed"));
	EventData.Instigator = this;
	EventData.Target = this;

	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(this, EventData.EventTag, EventData);
}

// Called when the game starts or when spawned
void ACharacterBase::BeginPlay()
{
	Super::BeginPlay();

	UE_LOG(LogTemp, Log, TEXT("[LockOn] BeginPlay %s: CameraControl=%s, LockOnPoint=%s, LockOn=%s"),
		*GetName(),
		CameraControlComponent ? TEXT("valid") : TEXT("NULL"),
		LockOnPointComponent ? TEXT("valid") : TEXT("NULL"),
		LockOnComponent ? TEXT("valid") : TEXT("NULL"));

	GrantAbilities(StartingAbilities);
}

UAbilitySystemComponent* ACharacterBase::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void ACharacterBase::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);
	}
}

// Called every frame
void ACharacterBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	TryCancelMontageByMoveInput();
}

void ACharacterBase::TryCancelMontageByMoveInput()
{
	// 无移动输入，不管
	const FVector MoveInput = GetLastMovementInputVector();
	if (MoveInput.IsNearlyZero())
	{
		return;
	}

	// 当前不在「允许被移动打断」的窗口，不管
	if (!TimelineRuleManagerComponent ||
		!TimelineRuleManagerComponent->IsRuleActive(static_cast<int32>(ETimelineRuleID::Cancel_AllowMove)))
	{
		return;
	}

	USkeletalMeshComponent* SkeletalMesh = GetMesh();
	if (!SkeletalMesh)
	{
		return;
	}

	UAnimInstance* AnimInstance = SkeletalMesh->GetAnimInstance();
	if (!AnimInstance)
	{
		return;
	}

	UAnimMontage* ActiveMontage = AnimInstance->GetCurrentActiveMontage();
	if (!ActiveMontage)
	{
		return;
	}

	// 打断后摇后回到 walk（而非直接冲刺），移动输入从 walk 重新蓄力才再冲刺
	if (UZZZCharacterMovementComponent* MoveComp = Cast<UZZZCharacterMovementComponent>(GetCharacterMovement()))
	{
		MoveComp->StopSprint();
	}

	StopAnimMontage(ActiveMontage);
}

// Called to bind functionality to input
void ACharacterBase::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (MoveAction)
		{
			EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ACharacterBase::Move);
		}
	}
}

void ACharacterBase::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();

	LastMoveAxis = Axis;
	LastMoveCallTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;

	if (!Controller)
	{
		return;
	}

	const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FVector Forward = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
	AddMovementInput(Forward, Axis.Y);
	AddMovementInput(Right, Axis.X);
}

