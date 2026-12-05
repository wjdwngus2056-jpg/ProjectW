// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WSkillTreeLibrary.h"
#include "WSkillTreeRules.h"

bool UWSkillTreeLibrary::ValidateTable(UDataTable* Table, TArray<FString>& Errors)
{
	FWSkillTreeRules Rules;
	return Rules.Initialize(Table, Errors);
}
