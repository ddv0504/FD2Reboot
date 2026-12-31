#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "FD2TraceCommandlet.generated.h"

UCLASS()
class UFD2TraceCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
