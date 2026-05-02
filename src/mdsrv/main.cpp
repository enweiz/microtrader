#include "md_service.h"
#include "../common/logger.h"

int main() {
    MicroTrader::MdService service;
    return service.run(
        "tcp://trading.openctp.cn:30011",  // front_addr
        "9999",                             // broker_id
        "18413",                            // user_id
        "123456"                            // password
    );
}
