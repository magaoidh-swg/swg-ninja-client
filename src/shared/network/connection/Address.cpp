// Address.cpp -- see Address.h.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>

#include "Address.h"

#include <cctype>
#include <cstdio>
#include <cstring>

Address::Address()
    : addr4(new struct sockaddr_in)
    , hostAddress("0.0.0.0")
{
    std::memset(addr4, 0, sizeof(struct sockaddr_in));
    addr4->sin_family = AF_INET;
}

Address::Address(const std::string &newHostAddress, const unsigned short newHostPort)
    : addr4(new struct sockaddr_in)
    , hostAddress(newHostAddress)
{
    std::memset(addr4, 0, sizeof(struct sockaddr_in));
    addr4->sin_port = htons(newHostPort);
    addr4->sin_family = AF_INET;
    // was an address supplied?
    if (hostAddress.size() > 0)
    {
        // Is the first byte a number? (host names begin with an alpha)
        if (!isdigit(static_cast<unsigned char>(hostAddress[0])))
        {
            HOSTENT *h = gethostbyname(hostAddress.c_str());
            if (h != 0)
            {
                std::memcpy(&addr4->sin_addr, h->h_addr_list[0], sizeof(addr4->sin_addr));
            }
            else
            {
                // the original retries once before giving up
                h = gethostbyname(hostAddress.c_str());
                if (h != 0)
                    std::memcpy(&addr4->sin_addr, h->h_addr_list[0], sizeof(addr4->sin_addr));
                else
                    std::memset(&addr4->sin_addr, 0, sizeof(addr4->sin_addr));
            }

            // replace the name with the dotted-decimal form of what we resolved
            const unsigned char *ip = reinterpret_cast<const unsigned char *>(&addr4->sin_addr);
            char name[17] = {"\0"};
            _snprintf(name, 17, "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
            hostAddress = name;
        }
        else
        {
            const unsigned long u = inet_addr(hostAddress.c_str());
            std::memcpy(&addr4->sin_addr, &u, sizeof(addr4->sin_addr));
        }
    }
    else
    {
        addr4->sin_addr.s_addr = INADDR_ANY;
    }
    convertFromSockAddr(*addr4);
}

Address::Address(const Address &source)
    : addr4(new struct sockaddr_in)
    , hostAddress(source.hostAddress)
{
    *addr4 = *source.addr4;
}

Address::Address(const struct sockaddr_in &ipv4addr)
    : addr4(new struct sockaddr_in)
    , hostAddress()
{
    convertFromSockAddr(ipv4addr);
}

Address::~Address()
{
    delete addr4;
}

Address &Address::operator=(const Address &rhs)
{
    if (this != &rhs)
    {
        hostAddress = rhs.hostAddress;
        *addr4 = *rhs.addr4;
    }
    return *this;
}

Address &Address::operator=(const struct sockaddr_in &rhs)
{
    convertFromSockAddr(rhs);
    return *this;
}

void Address::convertFromSockAddr(const struct sockaddr_in &source)
{
    const unsigned char *ip = reinterpret_cast<const unsigned char *>(&source.sin_addr);
    char name[17] = {"\0"};
    _snprintf(name, 17, "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
    hostAddress = name;
    if (addr4 != &source)
        *addr4 = source;
}

const std::string &Address::getHostAddress() const
{
    return hostAddress;
}

unsigned short Address::getHostPort() const
{
    return ntohs(addr4->sin_port);
}

const struct sockaddr_in &Address::getSockAddr4() const
{
    return *addr4;
}

bool Address::operator==(const Address &rhs) const
{
    return addr4->sin_addr.s_addr == rhs.addr4->sin_addr.s_addr &&
           addr4->sin_family == rhs.addr4->sin_family &&
           addr4->sin_port == rhs.addr4->sin_port;
}

bool Address::operator<(const Address &rhs) const
{
    return addr4->sin_addr.s_addr < rhs.addr4->sin_addr.s_addr ||
           (addr4->sin_addr.s_addr == rhs.addr4->sin_addr.s_addr && addr4->sin_port < rhs.addr4->sin_port);
}

bool Address::operator!=(const Address &rhs) const
{
    return !(rhs == *this);
}

bool Address::operator>(const Address &rhs) const
{
    return addr4->sin_addr.s_addr > rhs.addr4->sin_addr.s_addr ||
           (addr4->sin_addr.s_addr == rhs.addr4->sin_addr.s_addr && addr4->sin_port > rhs.addr4->sin_port);
}

size_t Address::hashFunction() const
{
    return addr4->sin_addr.s_addr;
}

bool Address::EqualFunction::operator()(const Address &lhs, const Address &rhs) const
{
    return lhs == rhs;
}

size_t Address::HashFunction::operator()(const Address &a) const
{
    return a.hashFunction();
}
