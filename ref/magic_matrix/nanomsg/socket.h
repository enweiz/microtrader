#ifndef MAGIC_NANOMSG_SOCKET_H
#define MAGIC_NANOMSG_SOCKET_H

#include <string>
#include <cstring>
#include <algorithm>
#include <exception>
#include <nlohmann/json.hpp>
#include <nanomsg/nn.h>
#include <nanomsg/nn.h>
#include <nanomsg/reqrep.h>
#include <nanomsg/pubsub.h>
#include <nanomsg/pipeline.h>

#include "smart_pointer_define.h"

#define MAX_MSG_LENGTH 16 * 1024
#define DEFAULT_NOTICE_TIMEOUT 1000

namespace magic_matrix
{
    namespace socket
    {
        enum class protocol : int
        {
            UNKNOWN = -1,
            REPLY = NN_REP,
            REQUEST = NN_REQ,
            PUSH = NN_PUSH,
            PULL = NN_PULL,
            PUBLISH = NN_PUB,
            SUBSCRIBE = NN_SUB
        };

        inline const std::string get_protocol_name(protocol p)
        {
            switch (p)
            {
                case protocol::REPLY:
                    return "rep";
                case protocol::REQUEST:
                    return "req";
                case protocol::PUSH:
                    return "push";
                case protocol::PULL:
                    return "pull";
                case protocol::PUBLISH:
                    return "pub";
                case protocol::SUBSCRIBE:
                    return "sub";
                default:
                    return "unknown";
            }
        }

        inline const protocol get_opposite_protol(protocol p)
        {
            switch (p)
            {
                case protocol::REPLY:
                    return protocol::REQUEST;
                case protocol::REQUEST:
                    return protocol::REPLY;
                case protocol::PUSH:
                    return protocol::PULL;
                case protocol::PULL:
                    return protocol::PUSH;
                case protocol::PUBLISH:
                    return protocol::SUBSCRIBE;
                case protocol::SUBSCRIBE:
                    return protocol::PUBLISH;
                default:
                    return protocol::UNKNOWN;
            }
        }

        class nn_exception : public std::exception
        {
        public:
            nn_exception() : errno_(nn_errno())
            {}

            virtual const char *what() const throw();

            int num() const;

        private:
            int errno_;
        };

        DECLARE_PTR(nn_exception)

        class socket
        {
        public:
            socket(protocol p) : socket(AF_SP, p, MAX_MSG_LENGTH)
            {};

            socket(int domain, protocol p) : socket(domain, p, MAX_MSG_LENGTH)
            {};

            socket(int domain, protocol p, int buffer_size);

            ~socket();

            void setsockopt(int level, int option, const void *optval, size_t optvallen);

            void setsockopt_str(int level, int option, std::string value);

            void setsockopt_int(int level, int option, int value);

            void getsockopt(int level, int option, void *optval, size_t *optvallen);

            int getsockopt_int(int level, int option);

            int bind(uint32_t port);

            int connect(const std::string &ip,uint32_t port);

            void shutdown(int how = 0);

            void close();

            int send(const std::string &msg, int flags = NN_DONTWAIT) const;

            int recv(int flags = NN_DONTWAIT);

            const std::string &recv_msg(int flags = NN_DONTWAIT);

            int send_json(const nlohmann::json &msg, int flags = NN_DONTWAIT) const;

            nlohmann::json recv_json(int flags = 0);

            const std::string &request(const std::string &json_message);

            const protocol get_protocol() const
            { return protocol_; };

            const std::string &get_url() const
            { return url_; };

            const std::string &last_message() const
            { return message_; };

        private:
            int sock_;
            protocol protocol_;
            std::string url_;
            std::vector<char> buf_;
            std::string message_;

            /*  Prevent making copies of the socket by accident. */
            socket(const socket &);

            void operator=(const socket &);
        };

        DECLARE_PTR(socket)
    }
}

#endif //KUNGFU_NANOMSG_SOCKET_H
