#pragma once

#include "strategy.h"
#include "StgyIFUseMa.h"
#include "HuDie.h"
#include "DemoStrategy.h"

class CStrategyFactory
{
public:
	static IStrategy * CreateStrategy(int stype);
};