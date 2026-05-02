#ifndef MAGIC_IO_H
#define MAGIC_IO_H

#include "socket.h"
#include "smart_pointer_define.h"

namespace magic_matrix
{

    namespace socket
    {
        class publisher
        {
        public:

            virtual ~publisher() = default;

            virtual int notify() = 0;

            virtual int publish(const std::string &json_message) = 0;
        };

        DECLARE_PTR(publisher)

        class observer
        {
        public:

            virtual ~observer() = default;

            virtual bool wait() = 0;

            virtual const std::string &get_notice() = 0;
        };

        DECLARE_PTR(observer)

        //master
        class nanomsg_publisher_master:public publisher
        {
        public:
            nanomsg_publisher_master(bool low_latency): socket_(protocol::PUBLISH), low_latency_(low_latency)
            {}

             ~nanomsg_publisher_master() override
            {
                socket_.close();
            }

            void init(uint32_t port) 
            {
               socket_.bind(port);
            }

            int notify() override
            {
                return low_latency_ ? 0 : publish("{}");
            }

            int publish(const std::string &json_message) override
            {
                return socket_.send(json_message);
            }

        
        private:
            socket socket_;
            const bool low_latency_;
        };

        class nanomsg_observer_master : public observer
        {
        public:
            nanomsg_observer_master(bool low_latency) :low_latency_(low_latency),socket_(protocol::PULL), recv_flags_(low_latency ? NN_DONTWAIT : 0)
            {}

            ~nanomsg_observer_master() override
            {
                socket_.close();
            }

            void init(uint32_t port)
            {
               socket_.bind(port);
                if (! low_latency_)
                {
                    socket_.setsockopt_int(NN_SOL_SOCKET, NN_RCVTIMEO, DEFAULT_NOTICE_TIMEOUT);
                }
            }

            bool wait() override
            {
                return socket_.recv(recv_flags_) > 0;
            }

            const std::string &get_notice() override
            {
                return socket_.last_message();
            }

        private:
            const bool low_latency_;
            socket socket_;
            int recv_flags_;
        };

        class io_device_master
        {
        public:
            io_device_master(bool low_latency,uint32_t publish_port,uint32_t pull_port)
            {
                auto publisher = std::make_shared<nanomsg_publisher_master>(low_latency);
                publisher->init(publish_port);
                publisher_ = publisher;
                auto observer = std::make_shared<nanomsg_observer_master>(low_latency);
                observer->init(pull_port);
                observer_ = observer;
            }

            publisher_ptr get_publiser()
            {
                return publisher_;
            }

            observer_ptr get_observer()
            {
                return observer_;
            }

        private:
            publisher_ptr publisher_;
            observer_ptr observer_;
        };

        DECLARE_PTR(io_device_master)

        //client
         class nanomsg_publisher_client:public publisher
        {
        public:
            nanomsg_publisher_client(bool low_latency): socket_(protocol::PUSH), low_latency_(low_latency)
            {}

             ~nanomsg_publisher_client() override
            {
                socket_.close();
            }

            void init(const std::string& ip, uint32_t port) 
            {
               socket_.connect(ip,port);
            }

            int notify() override
            {
                return low_latency_ ? 0 : publish("{}");
            }

            int publish(const std::string &json_message) override
            {
                return socket_.send(json_message);
            }

        
        private:
            socket socket_;
            const bool low_latency_;
        };

        class nanomsg_observer_client : public observer
        {
        public:
            nanomsg_observer_client(bool low_latency) :low_latency_(low_latency),socket_(protocol::SUBSCRIBE), recv_flags_(low_latency ? NN_DONTWAIT : 0)
            {}

            ~nanomsg_observer_client() override
            {
                socket_.close();
            }

            void init(const std::string& ip, uint32_t port)
            {
                socket_.connect(ip,port);
                socket_.setsockopt_str(NN_SUB, NN_SUB_SUBSCRIBE, "");
                if (! low_latency_)
                {
                    socket_.setsockopt_int(NN_SOL_SOCKET, NN_RCVTIMEO, DEFAULT_NOTICE_TIMEOUT);
                }
            }

            bool wait() override
            {
                return socket_.recv(recv_flags_) > 0;
            }

            const std::string &get_notice() override
            {
                return socket_.last_message();
            }

        private:
            const bool low_latency_;
            socket socket_;
            int recv_flags_;
        };

        class io_device_client
        {
        public:
            io_device_client(bool low_latency,const std::string& ip, uint32_t subscribe_port, uint32_t push_port)
            {
                auto publisher = std::make_shared<nanomsg_publisher_client>(low_latency);
                publisher->init(ip, push_port);
                publisher_ = publisher;
                auto observer = std::make_shared<nanomsg_observer_client>(low_latency);
                observer->init(ip, subscribe_port);
                observer_ = observer;
            }

            publisher_ptr get_publiser()
            {
                return publisher_;
            }

            observer_ptr get_observer()
            {
                return observer_;
            }

        private:
            publisher_ptr publisher_;
            observer_ptr observer_;
        };

        DECLARE_PTR(io_device_client)
    }
}
#endif //KUNGFU_IO_H