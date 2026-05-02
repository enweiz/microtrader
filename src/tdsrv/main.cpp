#include "td_service.h"
#include "../common/logger.h"

int main() {
    MicroTrader::TdService service;
    return service.run(
        "tcp://trading.openctp.cn:30001",  // front_addr
        "9999",                             // broker_id
        "17797",                            // user_id (sim account)
        "123456"                            // password
    );
}
