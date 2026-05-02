#include "dual_ma_strategy.h"
#include "../../strategy/strategy_runner.h"
#include "../../common/logger.h"
#include <string>
#include <vector>

int main(int argc, char* argv[]) {
    std::string name = "DualMA";
    int id = 1;
    std::vector<std::string> instruments;

    MicroTrader::StrategyRunner::parse_args(argc, argv, name, id, instruments);

    if (instruments.empty()) {
        // Use default instrument for testing
        instruments.push_back("ag2506");
    }

    MicroTrader::init_logger(name);

    MicroTrader::DualMAStrategy strategy(name, id);
    MicroTrader::StrategyRunner runner;

    return runner.run(&strategy, instruments);
}
