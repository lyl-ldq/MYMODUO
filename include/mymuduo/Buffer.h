#pragma once
#include <algorithm>
#include <cstddef>
#include <unistd.h>
#include <vector>
#include <string>
class Buffer {
public:
    static const size_t KCheapPrepend = 8;
    static const size_t KInitialSize = 1024;
    explicit Buffer(size_t initialSize = KInitialSize)
        : buffer_(KCheapPrepend + initialSize), readerIndex(KCheapPrepend), writerIndex(KCheapPrepend) {}
    size_t readableBytes() const { return writerIndex - readerIndex; }
    size_t writableBytes() const { return buffer_.size() - writerIndex; }
    size_t prependableBytes() const { return readerIndex; }
    const char *peek() const { return begin() + readerIndex; }

    void retrieve(size_t len) {
        if (len < readableBytes())
        {
            readerIndex += len;
        } else
        {
            retrieveAll();
        }
    }
    void retrieveAll() { readerIndex = writerIndex = KCheapPrepend; }

    std::string retrieveAllAsString() { return retrieveAsString(readableBytes()); }

    std::string retrieveAsString(size_t len) {
        std::string result(peek(), len);
        retrieve(len);
        return result;
    }

    void ensureWriteableBytes(size_t len) {
        if (writableBytes() < len)
        {
            makeSpace(len);
        }
    }
    void append(const char *data, size_t len) {
        ensureWriteableBytes(len);
        std::copy(data, data + len, beginWrite());
        writerIndex += len;
    }
    char *beginWrite() { return begin() + writerIndex; }
    const char *beginWrite() const { return begin() + writerIndex; }

    ssize_t readFd(int fd, int *saveErrno);
    ssize_t writeFd(int fd, int *saveError);

private:
    char *begin() { return buffer_.data(); }
    const char *begin() const { return buffer_.data(); }

    void makeSpace(size_t len) {
        if (writableBytes() + prependableBytes() < len + KCheapPrepend)
        {
            buffer_.resize(writerIndex + len);
        } else
        {
            size_t resdable = readableBytes();
            std::copy(begin() + readerIndex, begin() + writerIndex, begin() + KCheapPrepend);
            readerIndex = KCheapPrepend;
            writerIndex = readerIndex + resdable;
        }
    }
    std::vector<char> buffer_;
    size_t readerIndex;
    size_t writerIndex;
};