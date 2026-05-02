#include "StrategyFactory.h"

IStrategy * CStrategyFactory::CreateStrategy( int stype )
{
	IStrategy * pStrategy = NULL;
	switch(stype)
	{
	case 1001:
		pStrategy = new IFUseMa();
		break;
	case 1002:
		pStrategy = new CHuDie();
		break;
	case 1003:
		pStrategy = new DemoStrategy();
		break;
	}
	return pStrategy;
}
