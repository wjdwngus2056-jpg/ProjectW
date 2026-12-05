// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WSkillTreeLibrary.h"
#include "WSkillTreeRules.h"

TArray<FString> UWSkillTreeLibrary::ValidateTable(UDataTable* Table)
{
	FWSkillTreeRules Rules;
	TArray<FString> Errors;
	Rules.Initialize(Table, Errors);
	return Errors;
}
