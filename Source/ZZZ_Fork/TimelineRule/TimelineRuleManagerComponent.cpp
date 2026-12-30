// Fill out your copyright notice in the Description page of Project Settings.

#include "TimelineRuleManagerComponent.h"
#include "Animation/AnimMontage.h"

UTimelineRuleManagerComponent::UTimelineRuleManagerComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UTimelineRuleManagerComponent::BeginPlay()
{
	Super::BeginPlay();
	RuleRefCount.Empty();
}

void UTimelineRuleManagerComponent::AddRule(int32 RuleID, UAnimMontage* Montage)
{
	if (!Montage) return;

	RuleRefCount.FindOrAdd(FRuleRefKey(RuleID, Montage))++;
}

void UTimelineRuleManagerComponent::RemoveRuleByMontageAndId(int32 RuleID, UAnimMontage* Montage)
{
	if (!Montage) return;

	FRuleRefKey Key(RuleID, Montage);
	int32* Ptr = RuleRefCount.Find(Key);
	if (!Ptr) return;

	(*Ptr)--;
	if (*Ptr <= 0)
	{
		RuleRefCount.Remove(Key);
	}
}

bool UTimelineRuleManagerComponent::IsRuleActive(int32 RuleId) const
{
	for (const auto& Pair : RuleRefCount)
	{
		if (Pair.Key.RuleID == RuleId && Pair.Value > 0)
		{
			return true;
		}
	}
	return false;
}

void UTimelineRuleManagerComponent::ClearRulesForMontage(UAnimMontage* Montage)
{
	if (!Montage) return;

	for (auto It = RuleRefCount.CreateIterator(); It; ++It)
	{
		if (It.Key().Montage.Get() == Montage)
		{
			It.RemoveCurrent();
		}
	}
}

FDT_TimelineRuleRow* UTimelineRuleManagerComponent::GetRuleMeta(int32 RuleID) const
{
	if (!TimelineRuleTable) return nullptr;

	static const FString Context = TEXT("GetRuleMeta");
	TArray<FDT_TimelineRuleRow*> AllRows;
	TimelineRuleTable->GetAllRows(Context, AllRows);

	for (FDT_TimelineRuleRow* Row : AllRows)
	{
		if (Row && Row->RuleID == RuleID)
		{
			return Row;
		}
	}
	return nullptr;
}
