#include "io_device.h"
#include <iostream>

using namespace magic_matrix::socket;


int main()
{
    io_device_master master(true,8888,9999);
   
    while(1)
    {
        master.get_publiser()->publish("topic1|this is topic 1");
        master.get_publiser()->publish("topic2|this is topic 2");

        if(master.get_observer()->wait())
        {
            std::cout << "rec msg from client ..." << std::endl;
        }

        ::sleep(1);
    }
    
}