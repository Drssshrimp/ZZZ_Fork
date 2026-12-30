// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "TimelineRuleIDs.generated.h"

/**
 * TimelineRule 规则 ID 枚举 —— 代码侧的「单一事实来源」。
 *
 * 每条规则在此定义一个符号名 + 固定数值，数值与 DT_TimelineRule 数据表里的
 * RuleID 严格对应。沟通/代码里引用符号名（如 ETimelineRuleID::Attack_ComboContinue），
 * 而非裸数字。
 *
 * 新增规则 = 在此追加一个枚举值（会触发重新编译），并在 DT_TimelineRule 里补一行元数据。
 * 数值必须唯一且稳定（不要重排已有值，否则已配置的 Montage 会串号）。
 */
UENUM(BlueprintType)
enum class ETimelineRuleID : uint8
{
	None = 0 UMETA(DisplayName = "未定义"),

	// ===== 示例占位：后续按 ZZZ 招式逐个补齐 =====
	Attack_ComboContinue = 1 UMETA(DisplayName = "连段·继续窗口"),
	Attack_ComboReset    = 2 UMETA(DisplayName = "连段·重置窗口"),

	// ===== 取消权限：本 montage 这段"允许被 X 行为打断" =====
	Cancel_AllowDodge = 3 UMETA(DisplayName = "取消·允许闪避"),
	Cancel_AllowMove  = 4 UMETA(DisplayName = "取消·允许移动"),
	Cancel_AllowAttack = 5 UMETA(DisplayName = "取消·允许普攻"),
};
