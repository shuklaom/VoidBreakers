// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/Player/BasePlayerCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "Blueprint/UserWidget.h"
#include "Systems/Items/PickupComponent.h"
#include "Systems/Items/BasePickupItem.h"

ABasePlayerCharacter::ABasePlayerCharacter()
{
	bUseControllerRotationYaw = true;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->SetRelativeLocation(FVector(1.197563f, 40.689219f, 75.684804f));
	CameraBoom->SetRelativeRotation(FRotator(-10.0f, 0.0f, 0.0f));
	CameraBoom->TargetArmLength = 250.0f;
	CameraBoom->bUsePawnControlRotation = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	InventoryWidget = nullptr;
	bIsInventoryOpen = false;
}

void ABasePlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	
	if (auto EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {

		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ABasePlayerCharacter::Move);
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ABasePlayerCharacter::Look);

		EnhancedInputComponent->BindAction(InventoryAction, ETriggerEvent::Started, this, &ABasePlayerCharacter::ToggleInventory);

		EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Started, this, &ABasePlayerCharacter::Interact);
	}
}

void ABasePlayerCharacter::DoMove(float Right, float Forward)
{
	if (GetController())
	{
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void ABasePlayerCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() && !bIsInventoryOpen)
	{
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void ABasePlayerCharacter::DoJumpStart()
{
	if (CanJump())
	{
		Jump();
	}
}

void ABasePlayerCharacter::DoJumpEnd()
{
	if (CanJump())
	{
		StopJumping();
	}
}

void ABasePlayerCharacter::ToggleInventory()
{
	if (bIsInventoryOpen)
	{
		CloseInventory();
	}
	else
	{
		OpenInventory();
	}
}

void ABasePlayerCharacter::Interact()
{
	if (IsValid(CurrentInteractionTarget))
	{
		CurrentInteractionTarget->GetPickup()->TryPickup(this);
		if (IsValid(CurrentInteractionTarget))
		{
			CurrentInteractionTarget->ShowInteractionPrompt();
		}
	}
}

void ABasePlayerCharacter::UpdateInteractionTarget()
{
	ABasePickupItem* NewTarget = nullptr;

	if (FollowCamera)
	{
		const FVector TraceStart = FollowCamera->GetComponentLocation();
		const FVector TraceEnd = TraceStart + (FollowCamera->GetForwardVector() * InteractRange);

		FHitResult HitResult;
		FCollisionQueryParams QueryParams;
		QueryParams.AddIgnoredActor(this);

		if (GetWorld()->LineTraceSingleByChannel(HitResult, TraceStart, TraceEnd, ECC_Visibility, QueryParams))
		{
			NewTarget = Cast<ABasePickupItem>(HitResult.GetActor());
		}
	}

	if(NewTarget != CurrentInteractionTarget)
	{
		if (CurrentInteractionTarget)
		{
			CurrentInteractionTarget->HideInteractionPrompt();
		}
		if (NewTarget)
		{
			NewTarget->ShowInteractionPrompt();
		}
		CurrentInteractionTarget = NewTarget;
	}
}

void ABasePlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (auto PlayerController = Cast<APlayerController>(GetController()))
	{
		if (auto LocalPlayer = PlayerController->GetLocalPlayer())
		{
			if (auto Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				Subsystem->AddMappingContext(PlayerInputMappingContext, 0);
			}
		}
	}

	GetWorldTimerManager().SetTimer(InteractionCheckTimerHandle, this, &ABasePlayerCharacter::UpdateInteractionTarget, 0.1f, true);
}

void ABasePlayerCharacter::Move(const FInputActionValue& Value)
{
	FVector2D MovementVector = Value.Get<FVector2D>();

	DoMove(MovementVector.X, MovementVector.Y);
}

void ABasePlayerCharacter::Look(const FInputActionValue& Value)
{
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	float LookAxisVectorX = InvertMovement(LookAxisVector.X, bInvertCameraX);
	float LookAxisVectorY = InvertMovement(LookAxisVector.Y, bInvertCameraY);

	DoLook(LookAxisVectorX, LookAxisVectorY);
}

void ABasePlayerCharacter::OnBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{

}

void ABasePlayerCharacter::OnEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{

}

float ABasePlayerCharacter::InvertMovement(float Value, bool bIsInverted)
{
	return bIsInverted ? -Value : Value;
}

void ABasePlayerCharacter::OpenInventory()
{
	if (bIsInventoryOpen || !InventoryWidgetClass) return;

	APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (!PlayerController || !PlayerController->IsLocalController())
	{
		UE_LOG(LogTemp, Warning, TEXT("Cannot open inventory without a local player controller."));
		return;
	}

	if (!InventoryWidget)
	{
		InventoryWidget = CreateWidget<UUserWidget>(PlayerController, InventoryWidgetClass);
	}
	
	if (!InventoryWidget) return;

	InventoryWidget->AddToViewport();

	FInputModeGameAndUI InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetHideCursorDuringCapture(false);
	PlayerController->SetInputMode(InputMode);
	PlayerController->SetShowMouseCursor(true);

	int32 ViewportWidth = 0;
	int32 ViewportHeight = 0;
	PlayerController->GetViewportSize(ViewportWidth, ViewportHeight);
	if (ViewportWidth > 0 && ViewportHeight > 0)
	{
		PlayerController->SetMouseLocation(ViewportWidth / 2, ViewportHeight / 2);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("Cannot center the inventory cursor without a valid viewport size."));
	}

	bIsInventoryOpen = true;
}

void ABasePlayerCharacter::CloseInventory()
{
	if (!bIsInventoryOpen || !InventoryWidget) return;

	InventoryWidget->RemoveFromParent();

	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		PlayerController->SetShowMouseCursor(false);
		PlayerController->SetInputMode(FInputModeGameOnly());
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("Cannot restore game input without a player controller."));
	}
	
	bIsInventoryOpen = false;
}
