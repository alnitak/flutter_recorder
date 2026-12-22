#ifndef CIRCULAR_BUFFER_H
#define CIRCULAR_BUFFER_H

#include "common.h"
#include <iostream>
#include <vector>
#ifndef _IS_WIN_
#include <algorithm>
#endif

template<typename T = float>
class CircularBuffer
{
private:
    std::vector<T> buffer;
    unsigned int maxSize;
    unsigned int currentSize;
    unsigned int head;
    unsigned int tail;

public:
    CircularBuffer(unsigned int size) : buffer(size),
                                        maxSize(size),
                                        currentSize(0),
                                        head(0),
                                        tail(0) {}

    int size() { return currentSize; }

    void push(const std::vector<T> &values)
    {
        push(values.data(), (unsigned int)values.size());
    }

    void push(const T *values, unsigned int numValues)
    {
        if (maxSize == 0 || numValues == 0)
            return;

        // More than the buffer holds: only the last values are kept.
        if (numValues >= maxSize)
        {
            std::copy(values + (numValues - maxSize), values + numValues, buffer.begin());
            head = 0;
            tail = 0;
            currentSize = maxSize;
            return;
        }

        // Check if the buffer is full
        if (currentSize + numValues > maxSize)
        {
            unsigned int numToRemove = currentSize + numValues - maxSize;
            head = (head + numToRemove) % maxSize;
            currentSize -= numToRemove;
        }

        unsigned int numTail = std::min(numValues, maxSize - tail);

        // Copy values to the tail of the buffer
        std::copy(values, values + numTail, buffer.begin() + tail);

        // If there are remaining values, copy them to the head of the buffer
        if (numValues > numTail)
        {
            std::copy(values + numTail, values + numValues, buffer.begin());
        }

        tail = (tail + numValues) % maxSize;
        currentSize = std::min(currentSize + numValues, maxSize);
    }

    /// Moves up to [numValues] of the oldest values to [out], which has room
    /// for them, and returns how many it moved. Allocates nothing.
    unsigned int pop(T *out, unsigned int numValues)
    {
        if (maxSize == 0)
            return 0;

        numValues = std::min(numValues, currentSize);
        unsigned int numTail = std::min(numValues, maxSize - head);

        // Copy values from the head of the buffer
        std::copy(buffer.begin() + head, buffer.begin() + head + numTail, out);

        // If there are remaining values, copy them from the start of the buffer
        if (numValues > numTail)
        {
            std::copy(buffer.begin(), buffer.begin() + numValues - numTail, out + numTail);
        }

        head = (head + numValues) % maxSize;
        currentSize -= numValues;

        return numValues;
    }

    std::vector<T> pop(unsigned int numValues)
    {
        std::vector<T> poppedValues(std::min(numValues, currentSize));
        pop(poppedValues.data(), (unsigned int)poppedValues.size());
        return poppedValues;
    }

    /// Drops up to [numValues] of the oldest values. Allocates nothing.
    void drop(unsigned int numValues)
    {
        if (maxSize == 0)
            return;
        numValues = std::min(numValues, currentSize);
        head = (head + numValues) % maxSize;
        currentSize -= numValues;
    }

    /// Keeps the [numValues] oldest values and drops the ones that came
    /// after them. Allocates nothing.
    void keepOldest(unsigned int numValues)
    {
        if (maxSize == 0 || numValues >= currentSize)
            return;
        currentSize = numValues;
        tail = (head + numValues) % maxSize;
    }

    /// Drops every value. Allocates nothing.
    void clear()
    {
        head = 0;
        tail = 0;
        currentSize = 0;
    }

    void print() const
    {
        std::cout << "N: " << currentSize << " - ";
        for (unsigned int i = 0; i < currentSize; ++i)
        {
            unsigned int index = (head + i) % maxSize;
            std::cout << buffer[index] << " ";
        }
        std::cout << std::endl;
    }
};

#endif // CIRCULAR_BUFFER_H
