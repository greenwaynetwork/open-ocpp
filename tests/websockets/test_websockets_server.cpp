/*
Copyright (c) 2020 Cedric Jimenez
This file is part of OpenOCPP.

OpenOCPP is free software: you can redistribute it and/or modify
it under the terms of the GNU Lesser General Public License as published by
the Free Software Foundation, either version 2.1 of the License, or
(at your option) any later version.

OpenOCPP is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU Lesser General Public License for more details.

You should have received a copy of the GNU Lesser General Public License
along with OpenOCPP. If not, see <http://www.gnu.org/licenses/>.
*/

#include "IWebsocketServer.h"
#include "WebsocketFactory.h"
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest_wrapper.h"

#include <atomic>
#include <chrono>
#include <memory>
#include <string>
#include <thread>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

using namespace ocpp::websockets;

/** @brief TCP port of the server under test */
static constexpr uint16_t SERVER_PORT = 49216u;
/** @brief URL of the server under test */
static const std::string SERVER_URL = "ws://127.0.0.1:49216/ocpp/";

/** @brief Server listener which accepts all the connections */
class ServerListener : public IWebsocketServer::IListener
{
  public:
    /** @copydoc bool IWebsocketServer::IListener::wsAcceptConnection(const char*) */
    bool wsAcceptConnection(const char* ip_address) override
    {
        (void)ip_address;
        return true;
    }

    /** @copydoc bool IWebsocketServer::IListener::wsCheckCredentials(const char*, const std::string&, const std::string&) */
    bool wsCheckCredentials(const char* uri, const std::string& user, const std::string& password) override
    {
        (void)uri;
        (void)user;
        (void)password;
        return true;
    }

    /** @copydoc void IWebsocketServer::IListener::wsClientConnected(const char*, std::shared_ptr<IClient>) */
    void wsClientConnected(const char* uri, std::shared_ptr<IWebsocketServer::IClient> client) override
    {
        (void)uri;
        (void)client;
        connected_count++;
    }

    /** @copydoc void IWebsocketServer::IListener::wsClientFailedToConnect(const char*) */
    void wsClientFailedToConnect(const char* ip_address) override { (void)ip_address; }

    /** @copydoc void IWebsocketServer::IListener::wsServerError() */
    void wsServerError() override { }

    /** @brief Number of established websocket connections */
    std::atomic<unsigned int> connected_count{0};
};

/** @brief Send a websocket handshake with the given value for the Upgrade header
 *         using a raw TCP connection and return the HTTP status line of the response
 *         (empty string if the server closed the connection without any response) */
static std::string handshake(const std::string& upgrade_header_value)
{
    std::string status_line;

    // Connect to the server (the listening socket may not be ready yet)
    int fd = -1;
    for (int i = 0; (i < 50) && (fd < 0); i++)
    {
        fd = socket(AF_INET, SOCK_STREAM, 0);
        if (fd >= 0)
        {
            struct sockaddr_in addr = {};
            addr.sin_family         = AF_INET;
            addr.sin_port           = htons(SERVER_PORT);
            inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
            if (connect(fd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) != 0)
            {
                close(fd);
                fd = -1;
                std::this_thread::sleep_for(std::chrono::milliseconds(100u));
            }
        }
    }
    if (fd >= 0)
    {
        // Do not wait forever for the response
        struct timeval timeout = {};
        timeout.tv_sec         = 5;
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

        // Send the handshake
        const std::string request = "GET /ocpp/CP1 HTTP/1.1\r\n"
                                    "Host: 127.0.0.1:49216\r\n"
                                    "Upgrade: " +
                                    upgrade_header_value +
                                    "\r\n"
                                    "Connection: Upgrade\r\n"
                                    "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
                                    "Sec-WebSocket-Version: 13\r\n"
                                    "Sec-WebSocket-Protocol: ocpp1.6\r\n"
                                    "\r\n";
        if (send(fd, request.c_str(), request.size(), MSG_NOSIGNAL) == static_cast<ssize_t>(request.size()))
        {
            // Read the response until the end of the status line
            std::string response;
            char        buffer[512];
            ssize_t     received = 0;
            while ((response.find("\r\n") == std::string::npos) && ((received = recv(fd, buffer, sizeof(buffer), 0)) > 0))
            {
                response.append(buffer, static_cast<size_t>(received));
            }
            status_line = response.substr(0, response.find("\r\n"));
        }
        close(fd);
    }

    return status_line;
}

TEST_SUITE("Websocket server handshake")
{
    TEST_CASE("Upgrade header")
    {
        ServerListener                    listener;
        std::unique_ptr<IWebsocketServer> server(WebsocketFactory::newServer());
        IWebsocketServer::Credentials     credentials = {};
        server->registerListener(listener);
        REQUIRE(server->start(SERVER_URL, "ocpp1.6", credentials));

        // Nominal handshake
        CHECK_EQ(handshake("websocket"), "HTTP/1.1 101 Switching Protocols");

        // The value of the Upgrade header is case insensitive (RFC 6455, 4.2.1)
        CHECK_EQ(handshake("WebSocket"), "HTTP/1.1 101 Switching Protocols");
        CHECK_EQ(handshake("WEBSOCKET"), "HTTP/1.1 101 Switching Protocols");

        // Unknown upgrade : must be refused (this is the request of CVE-2025-11677 which made
        // libwebsockets call the upgrade callback with already released HTTP headers)
        const std::string status_line = handshake("not-a-websocket");
        CHECK_EQ(status_line.find("101"), std::string::npos);

        // The server must still be operational
        CHECK_EQ(handshake("websocket"), "HTTP/1.1 101 Switching Protocols");

        std::this_thread::sleep_for(std::chrono::milliseconds(100u));
        CHECK_EQ(listener.connected_count.load(), 4u);

        CHECK(server->stop());
    }
}
