// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/InteractionPromptWidget.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Systems/Items/ItemDataAsset.h"

void UInteractionPromptWidget::SetPromptText(const FText& NewText)
{
	if (PromptText)
	{
		PromptText->SetText(NewText);
	}
}

void UInteractionPromptWidget::SetPickupDetails(const UItemDataAsset* Item, int32 Quantity)
{
	if (!ensure(ItemName && ItemQuantity && ItemIcon))
	{
		return;
	}

	ItemName->SetText(Item ? Item->ItemName : FText::GetEmpty());
	ItemQuantity->SetText(Item
		? FText::Format(NSLOCTEXT("Pickup", "PickupQuantity", "x {0}"), FText::AsNumber(Quantity))
		: FText::GetEmpty());
	ItemIcon->SetBrushFromTexture(Item ? Item->Icon.Get() : nullptr);
	ItemIcon->SetVisibility(Item && Item->Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
}
