// Address.h -- an IPv4 address: a resolved host-name string plus a BSD sockaddr_in.
//
#ifndef SWG_NETWORK_CONNECTION_ADDRESS_H
#define SWG_NETWORK_CONNECTION_ADDRESS_H

#include <cstddef>
#include <string>

struct sockaddr_in;

class Address
{
public:
    Address();
    Address(const std::string &dottedDecimalIPv4Address, unsigned short hostPort);
    Address(const Address &source);
    Address(const struct sockaddr_in &ipv4sockaddr);
    ~Address();
    Address &operator=(const Address &rhs);
    Address &operator=(const struct sockaddr_in &rhs);
    bool operator<(const Address &rhs) const;
    bool operator==(const Address &rhs) const;
    bool operator!=(const Address &rhs) const;
    bool operator>(const Address &rhs) const;
    const std::string &getHostAddress() const;
    unsigned short getHostPort() const;
    size_t hashFunction() const;
    const struct sockaddr_in &getSockAddr4() const;

    struct EqualFunction
    {
        bool operator()(const Address &lhs, const Address &rhs) const;
    };

    struct HashFunction
    {
        size_t operator()(const Address &a) const;
    };

private:
    void convertFromSockAddr(const struct sockaddr_in &source);

private:
    struct sockaddr_in *addr4;
    std::string hostAddress;
};

#endif
