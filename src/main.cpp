#include <iostream>
#include <iomanip>
#include <string>
#include <chrono>
#include <thread>
#include <vector>
#include <fstream>
#include <sstream>
#include <random>
#include <atomic>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <fcntl.h>
#endif
#include "order_book.hpp"
#include "parser.hpp"
#include "logger.hpp"

using namespace OrderEngine;

class OrderBookServer {
public:
    OrderBookServer(int port = 8080) : port_(port) {
#ifdef _WIN32
        // Initialize Winsock
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            std::cerr << "WSAStartup failed\n";
            exit(1);
        }
#endif
    }
    
    ~OrderBookServer() {
#ifdef _WIN32
        WSACleanup();
#endif
    }
    
    void start() {
        // Initialize components
        order_book_.setTradeCallback([this](const Trade& trade) {
            logger_.logTrade(trade);
            std::cout << "TRADE: Buy Order " << trade.buy_order_id 
                      << " matched with Sell Order " << trade.sell_order_id
                      << " at price " << trade.price 
                      << " for quantity " << trade.quantity << "\n";
            total_trades_++;
        });
        
        logger_.start();
        order_book_.start();
        
        std::cout << "Ultra-Low Latency Order Book Engine Starting...\n";
        std::cout << "Server listening on port " << port_ << "\n";
        
        // Start threads
        std::thread console_thread(&OrderBookServer::consoleInputThread, this);
        std::thread stats_thread(&OrderBookServer::statsThread, this);
        std::thread tcp_thread(&OrderBookServer::tcpServerThread, this);
        
        // Wait for shutdown
        console_thread.join();
        
        // Cleanup
        running_ = false;
        if (stats_thread.joinable()) stats_thread.join();
        if (tcp_thread.joinable()) tcp_thread.join();
        
        order_book_.stop();
        logger_.stop();
    }
    
private:
    OrderBook order_book_;
    OrderParser parser_;
    TradeLogger logger_{"trades.csv"};
    int port_;
    std::atomic<bool> running_{true};
    std::atomic<uint64_t> total_trades_{0};
    
    void consoleInputThread() {
        std::cout << "Commands: 'quit', 'stats', or JSON orders\n";
        std::cout << "Example: {\"side\":\"buy\",\"price\":100.50,\"quantity\":10}\n\n";
        
        std::string input;
        while (std::getline(std::cin, input) && running_) {
            if (input == "quit" || input == "exit") {
                break;
            } else if (input == "stats") {
                printStats();
            } else if (!input.empty()) {
                processOrderString(input);
            }
        }
    }
    
    void processOrderString(const std::string& order_str) {
        auto start_time = std::chrono::high_resolution_clock::now();
        
        auto order = parser_.parseOrder(order_str);
        if (order) {
            order_book_.submitOrder(std::move(*order));
        } else {
            std::cout << "Error: Invalid order format\n";
        }
        
        auto end_time = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(
            end_time - start_time);
        
        std::cout << "Input processing: " << duration.count() << "µs | "
                  << "Buy orders: " << order_book_.getBuyOrdersCount() << " | "
                  << "Sell orders: " << order_book_.getSellOrdersCount() << "\n";
    }
    
    void statsThread() {
        while (running_) {
            std::this_thread::sleep_for(std::chrono::seconds(5));
            if (running_) {
                printStats();
            }
        }
    }
    
    void printStats() {
        std::cout << "\n=== PERFORMANCE STATS ===\n";
        std::cout << "Total Trades: " << total_trades_.load() << "\n";
        std::cout << "Buy Orders: " << order_book_.getBuyOrdersCount() << "\n";
        std::cout << "Sell Orders: " << order_book_.getSellOrdersCount() << "\n";
        std::cout << "========================\n\n";
    }
    
    void tcpServerThread() {
#ifdef _WIN32
        SOCKET server_fd = socket(AF_INET, SOCK_STREAM, 0);
        if (server_fd == INVALID_SOCKET) {
            std::cerr << "Socket creation failed\n";
            return;
        }
        
        sockaddr_in address;
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = INADDR_ANY;
        address.sin_port = htons(port_);
        
        if (bind(server_fd, (sockaddr*)&address, sizeof(address)) < 0) {
            std::cerr << "Bind failed\n";
            closesocket(server_fd);
            return;
        }
        
        if (listen(server_fd, 3) < 0) {
            std::cerr << "Listen failed\n";
            closesocket(server_fd);
            return;
        }
        
        std::cout << "TCP Server started on port " << port_ << "\n";
        
        while (running_) {
            sockaddr_in client_addr;
            int client_len = sizeof(client_addr);
            SOCKET client_fd = accept(server_fd, (sockaddr*)&client_addr, &client_len);
            
            if (client_fd != INVALID_SOCKET) {
                std::thread client_thread(&OrderBookServer::handleClient, this, client_fd);
                client_thread.detach();
            }
        }
        
        closesocket(server_fd);
#else
        int server_fd = socket(AF_INET, SOCK_STREAM, 0);
        if (server_fd == 0) {
            std::cerr << "Socket creation failed\n";
            return;
        }
        
        sockaddr_in address;
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = INADDR_ANY;
        address.sin_port = htons(port_);
        
        if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
            std::cerr << "Bind failed\n";
            close(server_fd);
            return;
        }
        
        if (listen(server_fd, 3) < 0) {
            std::cerr << "Listen failed\n";
            close(server_fd);
            return;
        }
        
        std::cout << "TCP Server started on port " << port_ << "\n";
        
        while (running_) {
            sockaddr_in client_addr;
            socklen_t client_len = sizeof(client_addr);
            int client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &client_len);
            
            if (client_fd >= 0) {
                std::thread client_thread(&OrderBookServer::handleClient, this, client_fd);
                client_thread.detach();
            }
        }
        
        close(server_fd);
#endif
    }
    
    void handleClient(int client_fd) {
        char buffer[1024] = {0};
#ifdef _WIN32
        SOCKET client_socket = (SOCKET)client_fd;
        int bytes_read = recv(client_socket, buffer, 1024, 0);
        if (bytes_read > 0) {
            std::string order_str(buffer);
            processOrderString(order_str);
        }
        closesocket(client_socket);
#else
        int bytes_read = read(client_fd, buffer, 1024);
        if (bytes_read > 0) {
            std::string order_str(buffer);
            processOrderString(order_str);
        }
        close(client_fd);
#endif
    }
};

int main(int argc, char* argv[]) {
    int port = 8080;
    if (argc > 1) {
        port = std::stoi(argv[1]);
    }
    
    try {
        OrderBookServer server(port);
        server.start();
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    
    return 0;
}
