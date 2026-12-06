/*
FILE : downloadFile.cpp
PROJECT : xstore
PROGRAMMER : 951261
DESCRIPTION : Downloads a file. If the file is larger than 4GB, it splits it into multiple parts.
*/

/**
 * ----------------------------------------------------------------------------
 * XboxTLS Example Client
 * ----------------------------------------------------------------------------
 * This is a minimal demonstration of the XboxTLS library running on a
 * modded Xbox 360. It showcases how to perform a secure TLS 1.2 connection
 * to a remote server using the BearSSL cryptographic library (embedded into
 * the XboxTLS implementation).
 *
 * ----------------------------------------------------------------------------
 * Features:
 * - Initializes the Xbox 360 network stack (XNet, Winsock).
 * - Resolves a domain name using Xbox 360's DNS (XNetDnsLookup).
 * - Supports TLS 1.2 with both RSA and Elliptic Curve (EC) trust anchors.
 * - Performs a secure TLS handshake and sends an HTTPS GET(POST also supported) request.
 * - Prints the received HTTP response using XboxTLS_Read and debug output.
 *
 * ----------------------------------------------------------------------------
 * Library Dependencies:
 * - XboxTLS (this project's core TLS wrapper).
 * - BearSSL (used internally for TLS 1.2, x.509, ECDSA/RSA, HMAC, etc.).
 *
 * ----------------------------------------------------------------------------
 * Trust Anchor Notes:
 * This client supports two types of root certificate trust anchors:
 *   1. EC (Elliptic Curve) trust anchors - commonly used with modern CAs.
 *   2. RSA trust anchors - still widely used for backwards compatibility.
 *
 * The example provides pre-filled trust anchor values from:
 *   - Google Trust Services GTS Root R4 (EC P-384)
 *   - ISRG Root X1 (RSA 2048 / 65537)
 *
 * ----------------------------------------------------------------------------
 * Usage Notes:
 * - This client is designed for development/testing on modded Xbox 360 units.
 * - Built using the Xbox 360 XDK with support for WinSock and XNet.
 * - This implementation assumes you are targeting TLS 1.2 endpoints.
 *   It does not support TLS 1.3.
 *
 * ----------------------------------------------------------------------------
 * Author: Jakob Rangel
 * License: MIT / Open Source
 */
#include <iostream>

#include "XboxTLS.h"
#include "downloadFile.h"

extern "C" bool SaverIsQueueOverlayBlockingInput();
extern "C" void SaverGetQueueTag(char *outBuf, size_t outCap);
static const char *s_activeDownloadTitle = NULL;
#include "dns.h"
#include "parsing.h"
#include "OutputConsole.h"
#include "githubCert.h"
#include "settings.h"

#include <xtl.h>
#include "goDaddyRootCA.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define ERROR(s) (log_printf("\nERROR: %s\n", s))
#define DEBUG_PRINT(s) (log_printf(s));

unsigned long long outputBufferPointer = 0;

static const unsigned char EC_DN[] = { // GTS ROOT G4 Cert
    0x30, 0x47, 0x31, 0x0B, 0x30, 0x09, 0x06, 0x03, 0x55, 0x04, 0x06, 0x13,
    0x02, 0x55, 0x53, 0x31, 0x22, 0x30, 0x20, 0x06, 0x03, 0x55, 0x04, 0x0A,
    0x13, 0x19, 0x47, 0x6F, 0x6F, 0x67, 0x6C, 0x65, 0x20, 0x54, 0x72, 0x75,
    0x73, 0x74, 0x20, 0x53, 0x65, 0x72, 0x76, 0x69, 0x63, 0x65, 0x73, 0x20,
    0x4C, 0x4C, 0x43, 0x31, 0x14, 0x30, 0x12, 0x06, 0x03, 0x55, 0x04, 0x03,
    0x13, 0x0B, 0x47, 0x54, 0x53, 0x20, 0x52, 0x6F, 0x6F, 0x74, 0x20, 0x52,
    0x34};

static const unsigned char EC_Q[] = { // GTS ROOT G4 Cert
    0x04, 0xF3, 0x74, 0x73, 0xA7, 0x68, 0x8B, 0x60, 0xAE, 0x43, 0xB8, 0x35,
    0xC5, 0x81, 0x30, 0x7B, 0x4B, 0x49, 0x9D, 0xFB, 0xC1, 0x61, 0xCE, 0xE6,
    0xDE, 0x46, 0xBD, 0x6B, 0xD5, 0x61, 0x18, 0x35, 0xAE, 0x40, 0xDD, 0x73,
    0xF7, 0x89, 0x91, 0x30, 0x5A, 0xEB, 0x3C, 0xEE, 0x85, 0x7C, 0xA2, 0x40,
    0x76, 0x3B, 0xA9, 0xC6, 0xB8, 0x47, 0xD8, 0x2A, 0xE7, 0x92, 0x91, 0x6A,
    0x73, 0xE9, 0xB1, 0x72, 0x39, 0x9F, 0x29, 0x9F, 0xA2, 0x98, 0xD3, 0x5F,
    0x5E, 0x58, 0x86, 0x65, 0x0F, 0xA1, 0x84, 0x65, 0x06, 0xD1, 0xDC, 0x8B,
    0xC9, 0xC7, 0x73, 0xC8, 0x8C, 0x6A, 0x2F, 0xE5, 0xC4, 0xAB, 0xD1, 0x1D,
    0x8A};

static const unsigned char TA0_DN[] = {
    0x30, 0x32, 0x31, 0x0B, 0x30, 0x09, 0x06, 0x03, 0x55, 0x04, 0x06, 0x13,
    0x02, 0x55, 0x53, 0x31, 0x16, 0x30, 0x14, 0x06, 0x03, 0x55, 0x04, 0x0A,
    0x13, 0x0D, 0x4C, 0x65, 0x74, 0x27, 0x73, 0x20, 0x45, 0x6E, 0x63, 0x72,
    0x79, 0x70, 0x74, 0x31, 0x0B, 0x30, 0x09, 0x06, 0x03, 0x55, 0x04, 0x03,
    0x13, 0x02, 0x45, 0x37};

static const unsigned char TA0_EC_Q[] = {
    0x04, 0x41, 0xE8, 0x04, 0x93, 0x08, 0x58, 0x7F, 0xBE, 0x37, 0x30, 0x0C,
    0xC0, 0xA0, 0x41, 0xEA, 0xFE, 0x56, 0xDA, 0x84, 0x93, 0x3E, 0xC9, 0x00,
    0xDB, 0xAB, 0x67, 0x12, 0xCF, 0xF9, 0x4F, 0x53, 0x09, 0xE8, 0xA8, 0x2F,
    0xAB, 0x29, 0xE5, 0x9F, 0x15, 0x46, 0xF4, 0x5B, 0x62, 0x4E, 0x0F, 0xD4,
    0x83, 0x41, 0x99, 0xB7, 0x9F, 0x40, 0x72, 0x45, 0x1C, 0x2C, 0x5C, 0x4A,
    0x32, 0xA6, 0xC2, 0xDB, 0xC6, 0x05, 0x6A, 0x65, 0xFF, 0xDA, 0xDA, 0xF0,
    0x75, 0xB4, 0x40, 0x3B, 0x14, 0x68, 0x95, 0xB6, 0xA8, 0xE2, 0x6A, 0x71,
    0xE2, 0x74, 0x65, 0x51, 0x53, 0xDE, 0x16, 0xD4, 0x1E, 0x27, 0xC1, 0x33,
    0xFD};

const unsigned char RSA_DN[] = {
    0x30, 0x31, 0x31, 0x0B, 0x30, 0x09, 0x06, 0x03,
    0x55, 0x04, 0x06, 0x13, 0x02, 0x55, 0x53, 0x31,
    0x13, 0x30, 0x11, 0x06, 0x03, 0x55, 0x04, 0x0A,
    0x13, 0x0A, 0x49, 0x53, 0x52, 0x47, 0x20, 0x2C,
    0x49, 0x6E, 0x63, 0x2E, 0x31, 0x13, 0x30, 0x11,
    0x06, 0x03, 0x55, 0x04, 0x03, 0x13, 0x0A, 0x49,
    0x53, 0x52, 0x47, 0x20, 0x52, 0x6F, 0x6F, 0x74,
    0x20, 0x58, 0x31};
const unsigned char RSA_N[] = {
    0x00, 0xaf, 0x2f, 0x62, 0xe9, 0xf5, 0x3d, 0x1f, 0x64, 0x2e, 0x98, 0x0f, 0x09, 0x3a, 0x65, 0x9b,
    0xf5, 0x77, 0x6f, 0x47, 0xdc, 0x96, 0xf9, 0x4e, 0x58, 0x91, 0x1f, 0x94, 0xb6, 0x1b, 0x7f, 0x7d,
    0x25, 0xa4, 0x0c, 0xc2, 0x55, 0x43, 0xd6, 0x62, 0xe3, 0xf3, 0x82, 0xc5, 0x0b, 0x12, 0x4d, 0xb0,
    0x0e, 0xb3, 0x4c, 0x4e, 0xf0, 0xac, 0x6a, 0x26, 0x4e, 0xd3, 0x93, 0xf4, 0x39, 0xd2, 0xc8, 0x2c,
    0x3b, 0xc6, 0x0a, 0xc7, 0x57, 0x18, 0x6c, 0xd1, 0x60, 0x60, 0x87, 0xd8, 0xac, 0x00, 0x11, 0x5d,
    0xb3, 0x69, 0x6a, 0x25, 0x80, 0xa5, 0x6f, 0x84, 0x2c, 0x1b, 0x33, 0x61, 0x4a, 0xe7, 0xd1, 0x8d,
    0x1f, 0xa2, 0xb0, 0x0d, 0x2d, 0xea, 0xbb, 0x0e, 0x5f, 0xe2, 0x7f, 0xa5, 0x80, 0xd2, 0x5f, 0xb7,
    0x25, 0x34, 0xb0, 0x4e, 0x76, 0x9e, 0x2c, 0x83, 0x25, 0xb2, 0x3e, 0x33, 0xe7, 0x2d, 0x5e, 0x45,
    0x93, 0xa4, 0xb2, 0x2b, 0x73, 0x1a, 0x6c, 0xf4, 0x30, 0x95, 0x28, 0x3b, 0x6b, 0xa3, 0x75, 0x4d,
    0x38, 0xbe, 0x7a, 0x11, 0x3c, 0xdf, 0x71, 0x33, 0x4f, 0x0e, 0x9e, 0x6d, 0xe5, 0xa6, 0x76, 0x7e,
    0x3e, 0xf6, 0xf4, 0x91, 0x8a, 0xbe, 0x3d, 0xf4, 0x11, 0xc4, 0x91, 0x0a, 0xe3, 0x5c, 0x2f, 0xbe,
    0x2e, 0x27, 0x3e, 0x61, 0x61, 0xb4, 0x12, 0xfa, 0xb9, 0xd4, 0x26, 0x44, 0xbd, 0x1a, 0xd3, 0x12,
    0x68, 0x96, 0xa2, 0x92, 0x7a, 0x8b, 0x86, 0x4d, 0x12, 0x29, 0xa1, 0x77, 0x53, 0x4a, 0x9a, 0x35,
    0xe2, 0xa1, 0x56, 0x45, 0xc5, 0xf3, 0xd7, 0x70, 0xd7, 0x91, 0x9f, 0x8c, 0x1b, 0xdf, 0x1c, 0x0b,
    0xb1, 0x3d, 0xa7, 0xf2, 0xbb, 0xd9, 0x6b, 0x75, 0x8d, 0x2d, 0x7b, 0xc7, 0x19, 0x5b, 0x9f, 0x32,
    0xbc, 0x3a, 0x1a, 0xd5, 0xa3, 0x93, 0xb3, 0xf9, 0x75, 0x26, 0x2e, 0x67, 0xf2, 0x77, 0x93, 0x41};
const unsigned char RSA_E[] = {0x01, 0x00, 0x01}; // 65537

static const unsigned char TA0_RSA_DN[] = {
    0x30, 0x33, 0x31, 0x0B, 0x30, 0x09, 0x06, 0x03, 0x55, 0x04, 0x06, 0x13,
    0x02, 0x55, 0x53, 0x31, 0x16, 0x30, 0x14, 0x06, 0x03, 0x55, 0x04, 0x0A,
    0x13, 0x0D, 0x4C, 0x65, 0x74, 0x27, 0x73, 0x20, 0x45, 0x6E, 0x63, 0x72,
    0x79, 0x70, 0x74, 0x31, 0x0C, 0x30, 0x0A, 0x06, 0x03, 0x55, 0x04, 0x03,
    0x13, 0x03, 0x52, 0x31, 0x32};

static const unsigned char TA0_RSA_N[] = {
    0xDA, 0x98, 0x28, 0x74, 0xAD, 0xBE, 0x94, 0xFE, 0x3B, 0xE0, 0x1E, 0xE2,
    0xE5, 0x4B, 0x75, 0xAB, 0x2C, 0x12, 0x7F, 0xED, 0xA7, 0x03, 0x32, 0x7E,
    0x36, 0x97, 0xEC, 0xE8, 0x31, 0x8F, 0xA5, 0x13, 0x8D, 0x0B, 0x99, 0x2E,
    0x1E, 0xCD, 0x01, 0x51, 0x3D, 0x4C, 0xE5, 0x28, 0x6E, 0x09, 0x55, 0x31,
    0xAA, 0xA5, 0x22, 0x5D, 0x72, 0xF4, 0x2D, 0x07, 0xC2, 0x4D, 0x40, 0x3C,
    0xDF, 0x01, 0x23, 0xB9, 0x78, 0x37, 0xF5, 0x1A, 0x65, 0x32, 0x34, 0xE6,
    0x86, 0x71, 0x9D, 0x04, 0xEF, 0x84, 0x08, 0x5B, 0xBD, 0x02, 0x1A, 0x99,
    0xEB, 0xA6, 0x01, 0x00, 0x9A, 0x73, 0x90, 0x6D, 0x8F, 0xA2, 0x07, 0xA0,
    0xD0, 0x97, 0xD3, 0xDA, 0x45, 0x61, 0x81, 0x35, 0x3D, 0x14, 0xF9, 0xC4,
    0xC0, 0x5F, 0x6A, 0xDC, 0x0B, 0x96, 0x1A, 0xB0, 0x9F, 0xE3, 0x2A, 0xEA,
    0xBD, 0x2A, 0xD6, 0x98, 0xC7, 0x9B, 0x71, 0xAB, 0x3B, 0x74, 0x0F, 0x3C,
    0xDB, 0xB2, 0x60, 0xBE, 0x5A, 0x4B, 0x4E, 0x18, 0xE9, 0xDB, 0x2A, 0x73,
    0x5C, 0x89, 0x61, 0x65, 0x9E, 0xFE, 0xED, 0x3C, 0xA6, 0xCB, 0x4E, 0x6F,
    0xE4, 0x9E, 0xF9, 0x00, 0x46, 0xB3, 0xFF, 0x19, 0x4D, 0x2A, 0x63, 0xB3,
    0x8E, 0x66, 0xC6, 0x18, 0x85, 0x70, 0xC7, 0x50, 0x65, 0x6F, 0x3B, 0x74,
    0xE5, 0x48, 0x83, 0x0F, 0x08, 0x58, 0x5D, 0x2D, 0x23, 0x9D, 0x5E, 0xA3,
    0xFE, 0xE8, 0xDB, 0x00, 0xA1, 0xD2, 0xF4, 0xE3, 0x19, 0x4D, 0xF2, 0xEE,
    0x7A, 0xF6, 0x27, 0x9E, 0xE5, 0xCD, 0x9C, 0x2D, 0xA2, 0xF2, 0x7F, 0x9C,
    0x17, 0xAD, 0xEF, 0x13, 0x37, 0x39, 0xD1, 0xB4, 0xC8, 0x2C, 0x41, 0xD6,
    0x86, 0xC0, 0xE9, 0xEC, 0x21, 0xF8, 0x59, 0x1B, 0x7F, 0xB9, 0x3A, 0x7C,
    0x9F, 0x5C, 0x01, 0x9D, 0x62, 0x04, 0xC2, 0x28, 0xBD, 0x0A, 0xAD, 0x3C,
    0xCA, 0x10, 0xEC, 0x1B};

static const unsigned char TA0_RSA_E[] = {
    0x01, 0x00, 0x01};


// Yeah yeah, I know I already have this in 7z decompression
bool FormatBytes(
    unsigned long long bytes,
    char *output,
    size_t outputSize)
{
    if (!output || outputSize == 0)
        return false;

    static const char *units[] =
    {
        "B", "KB", "MB", "GB", "TB"
    };

    double value = (double)bytes;
    unsigned int unitIndex = 0;

    while (value >= 1024.0 && unitIndex < 4)
    {
        value /= 1024.0;
        ++unitIndex;
    }

    int result;

    if (unitIndex == 0)
    {
        result = _snprintf(
            output,
            outputSize,
            "%I64u B",
            bytes);
    }
    else if (value >= 100.0)
    {
        result = _snprintf(
            output,
            outputSize,
            "%.0f %s",
            value,
            units[unitIndex]);
    }
    else if (value >= 10.0)
    {
        result = _snprintf(
            output,
            outputSize,
            "%.1f %s",
            value,
            units[unitIndex]);
    }
    else
    {
        result = _snprintf(
            output,
            outputSize,
            "%.2f %s",
            value,
            units[unitIndex]);
    }

    // Older Microsoft implementations of _snprintf may not terminate
    // the output when truncation occurs.
    output[outputSize - 1] = '\0';

    return result >= 0 && (size_t)result < outputSize;
}

static bool WriteBody(FILE *file, const char *data, int len, unsigned long long *totalWritten, char *outputBuffer)
{
    if (len <= 0)
        return true;

    if (outputBuffer == NULL)
    {
        if (fwrite(data, 1, len, file) != (size_t)len)
            return false;
    }
    else
    {
        memcpy(outputBuffer + outputBufferPointer, data, len);
        outputBufferPointer += len;
    }

    *totalWritten += len;
    return true;
}

static bool WriteChunkedBody(ChunkedDecodeState *state, FILE *file, const char *data, int len, unsigned long long *totalWritten, char *outputBuffer)
{
    int pos = 0;

    while (pos < len && state->state != 3)
    {
        if (state->state == 0)
        {
            char c = data[pos++];

            if (c == '\r')
                continue;

            if (c == '\n')
            {
                unsigned long chunkSize;

                if (!ParseChunkSize(state->sizeLine, state->sizeLineLen, &chunkSize))
                    return false;

                state->sizeLineLen = 0;
                state->remaining = chunkSize;

                if (chunkSize == 0)
                    state->state = 3;
                else
                    state->state = 1;

                continue;
            }

            if (state->sizeLineLen >= (int)sizeof(state->sizeLine))
                return false;

            state->sizeLine[state->sizeLineLen++] = c;
        }
        else if (state->state == 1)
        {
            int bytesToWrite = (int)state->remaining;
            int available = len - pos;

            if (bytesToWrite > available)
                bytesToWrite = available;

            if (!WriteBody(file, data + pos, bytesToWrite, totalWritten, outputBuffer))
                return false;
			
            pos += bytesToWrite;
            state->remaining -= (unsigned long)bytesToWrite;

            if (state->remaining == 0)
                state->state = 2;
        }
        else if (state->state == 2)
        {
            char c = data[pos++];

            if (c == '\n')
                state->state = 0;
            else if (c != '\r')
                return false;
        }
    }

    return true;
}

unsigned long long parseContentLength(char *headerBuffer, size_t bufferLength)
{
    const char prevChar = headerBuffer[bufferLength - 1];
    headerBuffer[bufferLength - 1] = '\0';
    const char *contentLengthString = strstr(headerBuffer, "Content-Length: ");
    headerBuffer[bufferLength - 1] = prevChar;

    if (contentLengthString == NULL)
    { // no content length found in header
        return 0;
    }

    return _atoi64(contentLengthString + strlen("Content-Length: ")); // atoi should automatically stop when it sees the '\n' char
}

unsigned long long parseStatus(char *headerBuffer, size_t bufferLength)
{
    const char prevChar = headerBuffer[bufferLength - 1];
    headerBuffer[bufferLength - 1] = '\0';
    const char *statusString = strstr(headerBuffer, " ");
    headerBuffer[bufferLength - 1] = prevChar;

    if (statusString == NULL)
    { // no content length found in header
        return 0;
    }

    return _atoi64(statusString + strlen(" ")); // atoi should automatically stop when it sees the '\n' char
}

char *parseLocation(char *headerBuffer, size_t bufferLength, char *redirectURL, size_t urlSize)
{
    if (headerBuffer == NULL || redirectURL == NULL || urlSize == 0 || bufferLength == 0)
    {
        return NULL;
    }

    redirectURL[0] = '\0';

    const char prevChar = headerBuffer[bufferLength - 1];
    headerBuffer[bufferLength - 1] = '\0';
    const char *statusString = strstr(headerBuffer, "Location: ");
    headerBuffer[bufferLength - 1] = prevChar;

    if (statusString == NULL)
    { // no content length found in header
        return NULL;
    }

    const char *src = statusString + strlen("Location: ");

    size_t i = 0;
    while (src[i] != '\0' && src[i] != '\n' && src[i] != '\r')
    {
        if (i + 1 >= urlSize)
        {
            redirectURL[0] = '\0';
            return NULL;
        }

        redirectURL[i] = src[i];
        i++;
    }
    redirectURL[i] = '\0';

    return redirectURL;
}

static bool CopyTextToBuffer(const char *source, char *destination, unsigned long long *destinationSize)
{
    if (source == NULL || destination == NULL || destinationSize == NULL || *destinationSize == 0)
        return false;

    size_t sourceLength = strlen(source);
    size_t capacity = (size_t)*destinationSize;

    if (sourceLength >= capacity)
    {
        destination[0] = '\0';
        return false;
    }

    memcpy(destination, source, sourceLength + 1);
    *destinationSize = (unsigned long long)sourceLength;
    return true;
}

unsigned long long getClockLong()
{
    return (unsigned long long)clock();
}

// Function to check if a string ends with another string
bool endsWith(const std::string &fullString,
              const std::string &ending)
{
    // Check if the ending string is longer than the full
    // string
    if (ending.size() > fullString.size())
        return false;

    // Compare the ending of the full string with the target
    // ending
    return fullString.compare(fullString.size() - ending.size(),
                              ending.size(), ending) == 0;
}

int DumpResponse(XboxTLSContext *ctx,
                 const std::string filename,
                 char *outputBuffer,
                 unsigned long long *outputBufferSize,
                 char *redirectBuffer,
                 unsigned long long *redirectBufferSize,
                 void printFunction(const char *_format, ...),
                 const char *preReadBuf = NULL,
                 int preReadLen = 0)
{
    unsigned long long outputBufferSizeConst = 0;
    int responseCode = 0; // HTTP status code

    if (outputBuffer != NULL)
    {
        outputBufferSizeConst = *outputBufferSize;
    }

    outputBufferPointer = 0; // Whether writing to a buffer or not, it doesn't hurt to clear this

    const unsigned long long BUFFER_SIZE = 4 * 1024 * 1024;
    const unsigned long long MAX_FILE_SIZE = 0xF0000000;

    char *buffer = (char *)malloc(BUFFER_SIZE);

    if (buffer == NULL)
    {
        ERROR("MALLOC failed");
        return EXIT_FAILURE;
    }

    char *fileBuffer = (char *)malloc(BUFFER_SIZE);

    if (fileBuffer == NULL)
    {
        ERROR("MALLOC failed");
        free(buffer);
        return EXIT_FAILURE;
    }

    char headerBuffer[16 * 1024];
    unsigned long long headerLen = 0;
    bool headersDone = false;
    bool chunked = false;
    ChunkedDecodeState chunkedState;
    int r = 0;

    bool writeToBuffer = false; // should we write to a buffer instead of a file???
    bool splitFile = false;

    if (outputBuffer != NULL)
    {
        writeToBuffer = true;
    }

    FILE *file = NULL;
    if (!writeToBuffer)
    {
        if (endsWith(filename, std::string(".001")))
        {
            splitFile = true;
            std::cout << "Split file detected\n";
        }
        file = fopen(filename.c_str(), "wb");

        if (file == NULL)
        {
            printFunction("Failed to open file %s\n", filename.c_str());
            free(buffer);
            free(fileBuffer);
            return EXIT_FAILURE;
        }
        setvbuf(file, fileBuffer, _IOFBF, BUFFER_SIZE);
    }

    InitChunkedDecodeState(&chunkedState);

    unsigned long long startTime = (getClockLong() * (unsigned long long)1000) / (CLOCKS_PER_SEC);
    unsigned long long endTime = (getClockLong() * (unsigned long long)1000) / (CLOCKS_PER_SEC);

    unsigned long long totalWritten = 0;

    unsigned long long lastBytesWritten = 0;
    unsigned long long KBdownloaded = 0;

    unsigned long long totalContentLength = 0;

    unsigned long long beginTime = startTime;

    unsigned long long bytesWrittenToCurrentFile = 0;

    char *splitFilename = NULL;

    if (!writeToBuffer)
    {
        splitFilename = strdup(filename.c_str());
    }

    bool preReadConsumed = (preReadBuf == NULL || preReadLen <= 0);
    while ((!headersDone || writeToBuffer) &&
           ((!preReadConsumed) ? (memcpy(buffer, preReadBuf, (size_t)preReadLen), r = preReadLen, preReadConsumed = true, r > 0)
                               : ((r = XboxTLS_Read(ctx, buffer, BUFFER_SIZE)) > 0)))
    {
        const char *body = buffer;
        int bodyLen = r;

        if (writeToBuffer && totalWritten + r >= outputBufferSizeConst)
        {
            printFunction("Output Buffer Exhausted\n");
            goto failure;
        }

        if (!headersDone)
        {
            int copyLen = r;
            int headerEnd;

            if (copyLen > (int)sizeof(headerBuffer) - headerLen)
                copyLen = (int)sizeof(headerBuffer) - headerLen;

            memcpy(headerBuffer + headerLen, buffer, copyLen);
            headerLen += copyLen;

            headerEnd = FindHeaderEnd(headerBuffer, headerLen);
            if (headerEnd < 0)
            {
                if (headerLen >= (int)sizeof(headerBuffer))
                {
                    printFunction("HTTP headers too large\n");
                    goto failure;
                }

                continue;
            }

            const char tempChar = buffer[r - 1];
            buffer[r - 1] = '\0';
            // std::cout << buffer << "\n\n";
            buffer[r - 1] = tempChar;

            headersDone = true;
            chunked = HeaderContainsToken(headerBuffer, headerEnd, "Transfer-Encoding", "chunked");
            body = headerBuffer + headerEnd;
            bodyLen = headerLen - headerEnd;
            totalContentLength = parseContentLength(headerBuffer, headerEnd);

            int status = parseStatus(headerBuffer, headerEnd);
            responseCode = status; // value to return

            if (status != 200)
            {
                printFunction("Status: %d\n", status);

                switch (status)
                {
                case 429:
                    printFunction("Error: Too many requests \n");
                    break;
                case 404:
                    printFunction("Error: Page not found\n");
                    break;
                case 302:
                {
                    printFunction("Redirect Found, following\n");
                    char newURL[1024 * 5];
                    if (parseLocation(headerBuffer, headerEnd, newURL, sizeof(newURL)) == NULL)
                    {
                        printFunction("ERROR: Location header missing or too long\n");
                        goto failure;
                    }

                    if (redirectBuffer != NULL && redirectBufferSize != NULL)
                    {
                        if (!CopyTextToBuffer(newURL, redirectBuffer, redirectBufferSize))
                        {
                            printFunction("ERROR: Redirect URL buffer too small\n");
                            goto failure;
                        }
                    }
                    else if (writeToBuffer && outputBuffer != NULL && outputBufferSize != NULL)
                    {
                        if (!CopyTextToBuffer(newURL, outputBuffer, outputBufferSize))
                        {
                            printFunction("ERROR: Redirect URL buffer too small\n");
                            goto failure;
                        }
                    }
                    else if (filename.length() > 0 && file != NULL)
                    {
                        fprintf(file, "%s\n", newURL);
                    }
                    else
                    {
                        goto failure;
                    }

                    goto redirectSuccess;
                    break;
                }
                default:
                    break;
                }

                goto failure;
            }
        }

        if (chunked)
        {
            if (!WriteChunkedBody(&chunkedState, file, body, bodyLen, &totalWritten, outputBuffer))
            {
                printFunction("Failed to decode chunked HTTP body\n");
                goto failure;
            }
        }
        else if (!WriteBody(file, body, bodyLen, &totalWritten, outputBuffer))
        {
            printFunction("Failed to write to file\n");
            goto failure;
        }

        endTime = (getClockLong() * (unsigned long long)1000) / (CLOCKS_PER_SEC);

        if (endTime - startTime >= 1000)
        {
            int downloadSpeed = (int)((totalWritten * 1000) / (endTime - startTime));
            printFunction("Speed: %d Bytes/sec \n", downloadSpeed);
        }
    }

    // Check for chunked download (unlikely)
    if (chunked && splitFile)
    {
        printFunction("\nERROR: chunked split file not supported yet\n");

        if (file != NULL)
        {
            fclose(file);
        }
        free(buffer);
        free(fileBuffer);
        free(splitFilename);
        return EXIT_FAILURE;
    }

    while (chunked && (r = XboxTLS_Read(ctx, buffer, BUFFER_SIZE)) > 0) // Chunked download
    {
        const char *body = buffer;
        int bodyLen = r;

        if (chunked)
        {
            if (!WriteChunkedBody(&chunkedState, file, body, bodyLen, &totalWritten, outputBuffer))
            {
                printFunction("Failed to decode chunked HTTP body _2\n");
                break;
            }
        }

        endTime = (getClockLong() * (unsigned long long)1000) / (CLOCKS_PER_SEC);

        if (endTime - startTime >= 3000)
        {
            int downloadSpeed = (int)((totalWritten * 1000) / (endTime - startTime));
            printFunction("Speed: %d Bytes/sec \n", downloadSpeed);
        }
    }

    bytesWrittenToCurrentFile = totalWritten;

    bool paused = false;
    // Check for paused download
    XINPUT_STATE state;
    ZeroMemory(&state, sizeof(state));

    if (!chunked) // When dowloading from Vimms lair, we request that the files is NOT chunked, so this loop 99% of the time should be what is used to download the majority of the file (except the header of course!!!)
    {
        dprintf("If you wish to pause your download, press the Start button\n");
        unsigned int loopIter = 0;
        while ((r = XboxTLS_Read(ctx, buffer, BUFFER_SIZE)) > 0)
        {
            if (r + bytesWrittenToCurrentFile > MAX_FILE_SIZE && splitFile) // As both XFat and FAT32 only support 4GB files, all downloaded files must be split (file.001, file.002, etc..). Up to 9 parts (.009) is supported
            {
                printFunction("File overflowed, creating next split file part. ");

                size_t bytesThisFile = (size_t)(MAX_FILE_SIZE - bytesWrittenToCurrentFile);
                size_t bytesNextFile = (size_t)r - bytesThisFile;

                if (bytesThisFile > 0 && fwrite(buffer, 1, bytesThisFile, file) != bytesThisFile)
                {
                    printFunction("Failed to write to file\n");
                    goto failure;
                }

                totalWritten += bytesThisFile;
                bytesWrittenToCurrentFile += bytesThisFile;

                fclose(file);

                if (!IncrementSplitFilename(splitFilename))
                {
                    printFunction("\nERROR: failed to increment split filename %s\n\n", splitFilename);
                    break;
                }

                file = fopen(splitFilename, "wb");

                if (file == NULL)
                {
                    printFunction("\nERROR: failed to open %s\n\n", splitFilename);
                    ERROR("Faile to open new split file part");
                    break;
                }
                setvbuf(file, fileBuffer, _IOFBF, BUFFER_SIZE);

                if (bytesNextFile > 0 && fwrite(buffer + bytesThisFile, 1, bytesNextFile, file) != bytesNextFile)
                {
                    printFunction("Failed to write to file\n");
                    break;
                }

                totalWritten += bytesNextFile;
                r = (int)bytesNextFile;
                bytesWrittenToCurrentFile = 0;
                bytesWrittenToCurrentFile += bytesNextFile;

                printFunction("Created new split file part");

                continue;
            }

            if (fwrite(buffer, sizeof(buffer[0]), r, file) < r)
            {
                printFunction("Failed to write to file\n");
                goto failure;
            }

            if (((++loopIter) & 31U) == 0 && !SaverIsQueueOverlayBlockingInput() && XInputGetState(0, &state) == ERROR_SUCCESS) {
                if(state.Gamepad.wButtons & XINPUT_GAMEPAD_START) {
                    paused = true;
                    dprintf("\nDownload paused. Press Start to resume, or B to cancel the download\nIf you pause for too long, the download may fail to resume\n");

                    while (state.Gamepad.wButtons & XINPUT_GAMEPAD_START) {
                        Sleep(50);
                        if (XInputGetState(0, &state) != ERROR_SUCCESS) {
                            dprintf("Controller read error\n");
                            goto failure;
                        }
                    }
                }

                while(paused) {
                    ZeroMemory(&state, sizeof(state));

                    // Wait to be unpaused
                    if (XInputGetState(0, &state) == ERROR_SUCCESS) {
                        if(state.Gamepad.wButtons & XINPUT_GAMEPAD_START) {
                            paused = false;
                            dprintf("Resuming download\n");

                            while (state.Gamepad.wButtons & XINPUT_GAMEPAD_START) {
                                Sleep(50);
                                if (XInputGetState(0, &state) != ERROR_SUCCESS) {
                                    dprintf("Controller read error\n");
                                    goto failure;
                                }
                            }
                        } else if (state.Gamepad.wButtons & XINPUT_GAMEPAD_B) {
                            dprintf("Download Canceled\n");
                            responseCode = -67;
                            goto failure;
                        }
                    }
                    Sleep(100);
                }
            }


            totalWritten += r;
            bytesWrittenToCurrentFile += r;

            endTime = (getClockLong() * (unsigned long long)1000) / (CLOCKS_PER_SEC);

            if (endTime - startTime >= 3000)
            {
                unsigned long long tempTotalWritten = totalWritten;
                if (tempTotalWritten / (endTime - startTime) == 0 || tempTotalWritten / (endTime - beginTime) == 0)
                {
                    std::cout << "Divide by 0 error found\n";
                    // tempTotalWritten++;
                    char humanReadableDownloadedBytes[64] = "";
                    char humanReadableTotalBytes[64] = "";
                    FormatBytes(tempTotalWritten, humanReadableDownloadedBytes, sizeof(humanReadableDownloadedBytes));
                    FormatBytes(totalContentLength, humanReadableTotalBytes, sizeof(humanReadableTotalBytes));
                    printFunction("Downloaded %s out of %s, time: %llu\n", humanReadableDownloadedBytes, humanReadableTotalBytes, (endTime - beginTime) / (unsigned long long)1000);

                    endTime = (getClockLong() * (unsigned long long)1000) / (CLOCKS_PER_SEC);
                    startTime = endTime;
                    lastBytesWritten = tempTotalWritten;
                    continue;
                }
                else
                {
                    char humanReadableDownloadedBytes[1024] = "";
                    char humanReadableTotalBytes[1024] = "";
                    char humanReadableSpeed[1024] = "";
                    char humanReadableAverageSpeed[1024] = "";

                    unsigned long long elapsedTime = (endTime - beginTime) / 1000;
                    unsigned long long downloadSpeed = ( (tempTotalWritten - lastBytesWritten) * 1000 ) / (endTime - startTime);
                    unsigned long long averageDownloadSpeed = (tempTotalWritten * 1000) / (endTime - beginTime);
                    unsigned long long bytesRemaining = totalContentLength - tempTotalWritten;
                    unsigned long long timeRemaining = bytesRemaining / averageDownloadSpeed;

                    FormatBytes(tempTotalWritten, humanReadableDownloadedBytes, sizeof(humanReadableDownloadedBytes));
                    FormatBytes(totalContentLength, humanReadableTotalBytes, sizeof(humanReadableDownloadedBytes));
                    FormatBytes(downloadSpeed, humanReadableSpeed, sizeof(humanReadableDownloadedBytes));
                    FormatBytes(averageDownloadSpeed, humanReadableAverageSpeed, sizeof(humanReadableDownloadedBytes));

                    endTime = (getClockLong() * (unsigned long long)1000) / (CLOCKS_PER_SEC);
                    startTime = endTime;
                    lastBytesWritten = tempTotalWritten;
                    printFunction("Downloaded %s out of %s, Speed: %s/s, Average: %s/s, Time %llu s, Time Remaining %llu:%llu:%llu s\n",
                                  humanReadableDownloadedBytes, humanReadableTotalBytes, humanReadableSpeed, humanReadableAverageSpeed, (endTime - beginTime) / (unsigned long long)1000, timeRemaining / (unsigned long long)3600, (timeRemaining / (unsigned long long)60) % (unsigned long long)60, timeRemaining % (unsigned long long)60);
                    static unsigned int statusTickCount = 0;
                    if (s_activeDownloadTitle && *s_activeDownloadTitle && (++statusTickCount % 5 == 0))
                    {
                        char qTag[32] = {0};
                        SaverGetQueueTag(qTag, sizeof(qTag));
                        printFunction("[Downloading: %s%s]\n", qTag, s_activeDownloadTitle);
                    }
                }
            }
        }
    }

    if (outputBufferSize != NULL)
    {
        *outputBufferSize = totalWritten;
    }

    if (writeToBuffer)
    {
        outputBuffer[totalWritten] = '\0';
    }

    if (totalWritten != totalContentLength && totalContentLength != 0)
    {
        ERROR("Download has likely failed");
        goto failure;
    }

redirectSuccess:

    if (file != NULL)
        fclose(file);

    if (splitFilename != NULL)
        free(splitFilename);

    if (buffer != NULL)
        free(buffer);

    if (fileBuffer != NULL)
        free(fileBuffer);

    std::cout << "Download Complete\n";

    return responseCode;

failure:

    if (responseCode == 200)
    {
        responseCode = -1;
    }

    if (file != NULL)
        fclose(file);

    printFunction("Download Failed\n");

    if (splitFilename != NULL)
        free(splitFilename);

    if (buffer != NULL)
        free(buffer);

    if (fileBuffer != NULL)
        free(fileBuffer);

    return responseCode;
}

int addTrustAnchors(XboxTLSContext *ctx)
{
    // Set the hash algorithm to use for certificate validation (used by both EC and RSA trust anchors).
    // Note: SHA-384 is commonly used with modern certificates (e.g., GTS Root R4, ISRG Root X1),
    //       but this can be changed to SHA-256, SHA-512, etc., depending on the CA's signature.
    ctx->hashAlgo = XboxTLS_Hash_SHA384;

    // Step 3.1: Add EC trust anchor (if site uses this key type)
    if (!XboxTLS_AddTrustAnchor_EC(ctx, TA0_DN, sizeof(TA0_DN), TA0_EC_Q, sizeof(TA0_EC_Q), XboxTLS_Curve_secp384r1))
    {
        return EXIT_FAILURE;
    }

    if (!XboxTLS_AddTrustAnchor_EC(ctx, EC_DN, sizeof(EC_DN), EC_Q, sizeof(EC_Q), XboxTLS_Curve_secp384r1))
    {
        return EXIT_FAILURE;
    }

    if (!XboxTLS_AddTrustAnchor_EC(ctx, TA0_DN_GITHUB, sizeof(TA0_DN_GITHUB), TA0_EC_Q_GITHUB, sizeof(TA0_EC_Q_GITHUB), XboxTLS_Curve_secp256r1))
    {
        return EXIT_FAILURE;
    }

    if (!XboxTLS_AddTrustAnchor_RSA(ctx, RSA_DN, sizeof(RSA_DN), RSA_N, sizeof(RSA_N), RSA_E, sizeof(RSA_E)))
    {
        return EXIT_FAILURE;
    }

    if (!XboxTLS_AddTrustAnchor_RSA(ctx, TA0_RSA_DN, sizeof(TA0_RSA_DN), TA0_RSA_N, sizeof(TA0_RSA_N), TA0_RSA_E, sizeof(TA0_RSA_E)))
    {
        return EXIT_FAILURE;
    }

    if (!XboxTLS_AddTrustAnchor_RSA(ctx, IA_TA0_RSA_DN, sizeof(IA_TA0_RSA_DN), IA_TA0_RSA_N, sizeof(IA_TA0_RSA_N), IA_TA0_RSA_E, sizeof(IA_TA0_RSA_E)))
    {
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

static std::string PostHeaderName(std::string name)
{
    for (size_t i = 0; i < name.size(); ++i)
        name[i] = LowerAscii(name[i]);
    return name;
}

static bool ValidPostHeaderName(const std::string& name)
{
    return !name.empty() && name.find_first_not_of(
        "!#$%&'*+-.^_`|~0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ") == std::string::npos;
}

static bool ValidPostHeaderValue(const std::string& value)
{
    for (size_t i = 0; i < value.size(); ++i)
    {
        unsigned char c = (unsigned char)value[i];
        if ((c < 32 && c != '\t') || c == 127)
            return false;
    }
    return true;
}

static bool ParsePostSize(const std::string& text, unsigned int base, size_t& value)
{
    value = 0;
    const size_t limit = std::string().max_size();
    if (text.empty())
        return false;
    for (size_t i = 0; i < text.size(); ++i)
    {
        int digit = HexValue(text[i]);
        if (digit < 0 || (unsigned int)digit >= base || value > (limit - digit) / base)
            return false;
        value = value * base + digit;
    }
    return true;
}

struct HttpPostReader
{
    XboxTLSContext* ctx;
    HttpResponseInfo& response;
    std::string pending;

    HttpPostReader(XboxTLSContext* context, HttpResponseInfo& result) : ctx(context), response(result) {}

    bool ReadMore()
    {
        char buffer[4096];
        int received = XboxTLS_Read(ctx, buffer, sizeof(buffer));
        if (received <= 0)
        {
            response.error_message = "Failed to read a complete HTTPS response.";
            return false;
        }
        pending.append(buffer, received);
        return true;
    }

    bool ReadLine(std::string& line)
    {
        for (;;)
        {
            size_t end = pending.find("\r\n");
            if ((end == std::string::npos && pending.size() > 16384) ||
                (end != std::string::npos && end > 16384))
            {
                response.error_message = "HTTP response line is too long.";
                return false;
            }
            if (end != std::string::npos)
            {
                line.assign(pending, 0, end);
                pending.erase(0, end + 2);
                return true;
            }
            if (!ReadMore())
                return false;
        }
    }

    bool ReadBody(size_t length)
    {
        if (length > response.body.max_size() - response.body.size())
        {
            response.error_message = "HTTP response body is too large.";
            return false;
        }
        while (length > 0)
        {
            if (pending.empty() && !ReadMore())
                return false;
            size_t count = pending.size() < length ? pending.size() : length;
            response.body.append(pending, 0, count);
            pending.erase(0, count);
            length -= count;
        }
        return true;
    }
};

static HttpResponseInfo HTTP_GET_or_POST(
    const std::string& url,
    const bool POST_request = false, // set true for POST, false for GET
    const std::map<std::string, std::string>& headers = std::map<std::string, std::string>(),
    const std::string& body = std::string()
)
{
    HttpResponseInfo response;
    if (url.size() < 8 || !EqualsNoCase(url.c_str(), 8, "https://"))
    {
        response.error_message = "HTTP_POST requires an HTTPS URL.";
        return response;
    }
    for (size_t i = 0; i < url.size(); ++i)
    {
        if ((unsigned char)url[i] <= 32 || url[i] == 127)
        {
            response.error_message = "Invalid character in HTTPS URL.";
            return response;
        }
    }

    size_t pathStart = url.find_first_of("/?#", 8);
    std::string authority = url.substr(8, pathStart == std::string::npos ? std::string::npos : pathStart - 8);
    std::string domain = authority;
    size_t portStart = authority.find(':');
    size_t port = 443;
    if (portStart != std::string::npos)
    {
        domain = authority.substr(0, portStart);
        if (!ParsePostSize(authority.substr(portStart + 1), 10, port) || port == 0 || port > 65535)
        {
            response.error_message = "Invalid HTTPS port.";
            return response;
        }
    }
    if (domain.empty() || domain.find_first_of("@[]\\") != std::string::npos)
    {
        response.error_message = "Invalid or unsupported HTTPS hostname.";
        return response;
    }
    std::string path = pathStart == std::string::npos ? "/" : url.substr(pathStart);
    size_t fragment = path.find('#');
    if (fragment != std::string::npos)
        path.erase(fragment);
    if (path.empty() || path[0] != '/')
        path.insert(0, "/");

    char contentLength[32];
    _snprintf(contentLength, sizeof(contentLength), "%lu", (unsigned long)body.size());
    std::string request = (POST_request ? "POST " : "GET ") + path + " HTTP/1.1\r\nHost: " + authority +
        "\r\nContent-Length: " + contentLength + "\r\nConnection: close\r\n";
    bool hasContentType = false;
    bool hasAcceptEncoding = false;
    for (std::map<std::string, std::string>::const_iterator it = headers.begin(); it != headers.end(); ++it)
    {
        if (!ValidPostHeaderName(it->first) || !ValidPostHeaderValue(it->second))
        {
            response.error_message = "Invalid HTTP request header.";
            return response;
        }
        std::string name = PostHeaderName(it->first);
        if (name == "transfer-encoding")
        {
            response.error_message = "Request Transfer-Encoding is not supported.";
            return response;
        }
        if (name == "host" || name == "content-length" || name == "connection")
            continue;
        hasContentType = hasContentType || name == "content-type";
        hasAcceptEncoding = hasAcceptEncoding || name == "accept-encoding";
        request += it->first + ": " + it->second + "\r\n";
    }
    if (!hasContentType && POST_request) // GET request does not need Content-Type
        request += "Content-Type: application/x-www-form-urlencoded\r\n";
    if (!hasAcceptEncoding)
        request += "Accept-Encoding: identity, *;q=0\r\n";
    request += "\r\n";
    if (request.size() > 16384)
    {
        response.error_message = "HTTP request headers are too large.";
        return response;
    }

    XboxTLSContext ctx = {0};
    XNetStartupParams xnsp = {0};
    xnsp.cfgSizeOfStruct = sizeof(xnsp);
    xnsp.cfgFlags = XNET_STARTUP_BYPASS_SECURITY;
    bool networkStarted = false;
    bool winsockStarted = false;
    do
    {
        if (XNetStartup(&xnsp) != 0)
        {
            response.error_message = "Couldn't initialize the network stack.";
            break;
        }
        networkStarted = true;
        WSADATA wsadata;
        if (WSAStartup(MAKEWORD(2, 2), &wsadata) != 0)
        {
            response.error_message = "Couldn't initialize Winsock.";
            break;
        }
        winsockStarted = true;
        if (!XboxTLS_CreateContext(&ctx, domain.c_str()) || addTrustAnchors(&ctx) != EXIT_SUCCESS)
        {
            response.error_message = "Couldn't initialize TLS and its trust anchors.";
            break;
        }
        char ip[64] = {0};
        if (searchDnsCache(domain.c_str(), ip, sizeof(ip)) != 0 && !ResolveDNS(domain.c_str(), ip, sizeof(ip)) )
        {
            response.error_message = "Failed to resolve the HTTPS hostname.";
            break;
        }
        writeDnsCache(domain.c_str(), ip);
        if (!XboxTLS_Connect(&ctx, ip, domain.c_str(), (int)port))
        {
            response.error_message = "Failed to connect to the HTTPS server.";
            clearDnsCache();
            break;
        }
        if (XboxTLS_Write(&ctx, request.c_str(), (int)request.size()) != (int)request.size())
        {
            response.error_message = "Failed to send the HTTP request headers.";
            break;
        }
        for (size_t sent = 0; sent < body.size();)
        {
            int count = (int)(body.size() - sent > 16384 ? 16384 : body.size() - sent);
            if (XboxTLS_Write(&ctx, body.c_str() + sent, count) != count)
            {
                response.error_message = "Failed to send the HTTP request body.";
                break;
            }
            sent += count;
        }
        if (!response.error_message.empty())
            break;

        HttpPostReader reader(&ctx, response);
        std::string line;
        size_t headerBytes = 0;
        // Skip informational responses such as 100 Continue before the final response.
        do
        {
            response.headers.clear();
            if (!reader.ReadLine(line))
                break;
            headerBytes += line.size() + 2;
            if (line.size() < 12 || (line.compare(0, 9, "HTTP/1.0 ") != 0 && line.compare(0, 9, "HTTP/1.1 ") != 0) ||
                line[9] < '1' || line[9] > '5' || line[10] < '0' || line[10] > '9' ||
                line[11] < '0' || line[11] > '9' || (line.size() > 12 && line[12] != ' '))
            {
                response.error_message = "Invalid HTTP response status line.";
                break;
            }
            response.status_code = (line[9] - '0') * 100 + (line[10] - '0') * 10 + line[11] - '0';
            while (reader.ReadLine(line))
            {
                headerBytes += line.size() + 2;
                if (headerBytes > 16384)
                {
                    response.error_message = "HTTP response headers are too large.";
                    break;
                }
                if (line.empty())
                    break;
                size_t colon = line.find(':');
                if (colon == std::string::npos || !ValidPostHeaderName(line.substr(0, colon)) ||
                    !ValidPostHeaderValue(line.substr(colon + 1)))
                {
                    response.error_message = "Invalid HTTP response header.";
                    break;
                }
                std::string name = PostHeaderName(line.substr(0, colon));
                size_t first = line.find_first_not_of(" \t", colon + 1);
                std::string value = first == std::string::npos ? "" : line.substr(first, line.find_last_not_of(" \t") - first + 1);
                std::map<std::string, std::string>::iterator existing = response.headers.find(name);
                if (existing == response.headers.end())
                    response.headers[name] = value;
                else if (name == "content-length")
                {
                    if (existing->second != value)
                    {
                        response.error_message = "Conflicting HTTP Content-Length headers.";
                        break;
                    }
                }
                else
                    existing->second += (name == "set-cookie" ? "\n" : ", ") + value;
            }
            if (response.status_code == 101)
                response.error_message = "HTTP protocol upgrades are not supported.";
        } while (response.error_message.empty() && response.status_code < 200);
        if (!response.error_message.empty() || response.status_code == 204 || response.status_code == 304)
            break;

        std::map<std::string, std::string>::const_iterator transfer = response.headers.find("transfer-encoding");
        std::map<std::string, std::string>::const_iterator length = response.headers.find("content-length");
        if (transfer != response.headers.end())
        {
            if (PostHeaderName(transfer->second) != "chunked")
            {
                response.error_message = "Unsupported HTTP response Transfer-Encoding.";
                break;
            }
            while (reader.ReadLine(line))
            {
                size_t chunkSize;
                std::string sizeText = line.substr(0, line.find(';'));
                size_t sizeEnd = sizeText.find_last_not_of(" \t");
                sizeText.erase(sizeEnd == std::string::npos ? 0 : sizeEnd + 1);
                if (!ParsePostSize(sizeText, 16, chunkSize))
                {
                    response.error_message = "Invalid HTTP chunk size.";
                    break;
                }
                if (chunkSize == 0)
                {
                    // Consume trailers and their terminating empty line.
                    while (reader.ReadLine(line))
                    {
                        headerBytes += line.size() + 2;
                        if (headerBytes > 16384)
                        {
                            response.error_message = "HTTP response trailers are too large.";
                            break;
                        }
                        if (line.empty())
                            break;
                    }
                    break;
                }
                if (!reader.ReadBody(chunkSize))
                    break;
                if (!reader.ReadLine(line))
                    break;
                if (!line.empty())
                {
                    response.error_message = "Invalid HTTP chunk terminator.";
                    break;
                }
            }
        }
        else if (length != response.headers.end())
        {
            size_t contentSize;
            if (!ParsePostSize(length->second, 10, contentSize))
                response.error_message = "Invalid HTTP Content-Length.";
            else
                reader.ReadBody(contentSize);
        }
        else
        {
            // XboxTLS_Read also reports connection closure with a negative return value.
            response.body.swap(reader.pending);
            char buffer[4096];
            int received;
            while ((received = XboxTLS_Read(&ctx, buffer, sizeof(buffer))) > 0)
            {
                if ((size_t)received > response.body.max_size() - response.body.size())
                {
                    response.error_message = "HTTP response body is too large.";
                    break;
                }
                response.body.append(buffer, received);
            }
        }
    } while (false);

    XboxTLS_Free(&ctx);
    if (winsockStarted)
        WSACleanup();
    if (networkStarted)
        XNetCleanup();
    return response;
}

// unlike downloadFile, this function is intended for smaller GET refquests
HttpResponseInfo HTTP_GET(
    const std::string& url,
    const std::map<std::string, std::string>& headers) {
    return HTTP_GET_or_POST(url, false, headers);
}

HttpResponseInfo HTTP_POST(
    const std::string& url,
    const std::map<std::string, std::string>& headers,
    const std::string& body
) {
    return HTTP_GET_or_POST(url, true, headers, body);
}

// ============================================================================
// HTTP Range + Win32 64-bit file helpers for Direct-to-Part Multi-Stream
// ============================================================================
static const unsigned long long MULTI_SPLIT_MAX_FILE_SIZE = 0xF0000000ULL;

static bool GetWin32FileSize64(const char *path, unsigned long long *outSize)
{
    if (!path || !outSize) return false;
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER li;
    BOOL ok = GetFileSizeEx(h, &li);
    CloseHandle(h);
    if (!ok || li.QuadPart < 0) return false;
    *outSize = (unsigned long long)li.QuadPart;
    return true;
}

static bool TruncateWin32File64(const char *path, unsigned long long targetSize)
{
    if (!path) return false;
    HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER li;
    li.QuadPart = (LONGLONG)targetSize;
    BOOL ok = SetFilePointerEx(h, li, NULL, FILE_BEGIN) && SetEndOfFile(h);
    CloseHandle(h);
    return ok ? true : false;
}

static bool ReadMultiResumeFile(const std::string &baseFilename,
                                unsigned long long *outTotal,
                                unsigned int *outChunkSize,
                                unsigned long long *outCommitted)
{
    std::string rpath = baseFilename + ".resume";
    FILE *f = fopen(rpath.c_str(), "r");
    if (!f) return false;
    unsigned long long t = 0, c = 0;
    unsigned int cs = 0;
    int n = fscanf(f, "%I64u %u %I64u", &t, &cs, &c);
    fclose(f);
    if (n != 3 || t == 0 || cs == 0 || c == 0 || c >= t) return false;
    *outTotal = t;
    *outChunkSize = cs;
    *outCommitted = c;
    return true;
}

static void WriteMultiResumeFile(const std::string &baseFilename,
                                 unsigned long long total,
                                 unsigned int chunkSize,
                                 unsigned long long committed)
{
    std::string rpath = baseFilename + ".resume";
    FILE *f = fopen(rpath.c_str(), "w");
    if (!f) return;
    fprintf(f, "%I64u %u %I64u\n", total, chunkSize, committed);
    fflush(f);
    fclose(f);
}

static bool VerifyExistingSplitBytes(const std::string &baseFilename,
                                     bool splitFile,
                                     unsigned long long committedBytes,
                                     std::string &outActivePartPath,
                                     unsigned long long &outActivePartOffset)
{
    if (committedBytes == 0) return false;
    if (!splitFile)
    {
        unsigned long long sz = 0;
        if (!GetWin32FileSize64(baseFilename.c_str(), &sz) || sz < committedBytes)
            return false;
        outActivePartPath = baseFilename;
        outActivePartOffset = committedBytes;
        return true;
    }

    int targetPart = (int)(committedBytes / MULTI_SPLIT_MAX_FILE_SIZE);
    unsigned long long partOffset = committedBytes % MULTI_SPLIT_MAX_FILE_SIZE;

    char *curName = strdup(baseFilename.c_str());
    if (!curName) return false;

    for (int p = 0; p < targetPart; ++p)
    {
        unsigned long long sz = 0;
        if (!GetWin32FileSize64(curName, &sz) || sz != MULTI_SPLIT_MAX_FILE_SIZE)
        {
            free(curName);
            return false;
        }
        if (!IncrementSplitFilename(curName))
        {
            free(curName);
            return false;
        }
    }

    if (partOffset > 0)
    {
        unsigned long long sz = 0;
        if (!GetWin32FileSize64(curName, &sz) || sz < partOffset)
        {
            free(curName);
            return false;
        }
    }

    outActivePartPath = curName;
    outActivePartOffset = partOffset;
    free(curName);
    return true;
}

static const char *FindHeaderValueCI(const char *hdr, int hdrLen, const char *name, int *outValLen)
{
    int nameLen = (int)strlen(name);
    int pos = 0;
    while (pos < hdrLen)
    {
        int lineEnd = pos;
        while (lineEnd < hdrLen && hdr[lineEnd] != '\r' && hdr[lineEnd] != '\n')
            lineEnd++;

        int lineLen = lineEnd - pos;
        if (lineLen > nameLen + 1 && hdr[pos + nameLen] == ':')
        {
            bool match = true;
            for (int i = 0; i < nameLen; ++i)
            {
                if (LowerAscii(hdr[pos + i]) != LowerAscii(name[i]))
                {
                    match = false;
                    break;
                }
            }
            if (match)
            {
                int valStart = pos + nameLen + 1;
                while (valStart < lineEnd && (hdr[valStart] == ' ' || hdr[valStart] == '\t'))
                    valStart++;
                int valEnd = lineEnd;
                while (valEnd > valStart && (hdr[valEnd - 1] == ' ' || hdr[valEnd - 1] == '\t'))
                    valEnd--;
                if (outValLen)
                    *outValLen = valEnd - valStart;
                return hdr + valStart;
            }
        }

        pos = lineEnd;
        while (pos < hdrLen && (hdr[pos] == '\r' || hdr[pos] == '\n'))
            pos++;
    }
    return NULL;
}

static unsigned long long ParseU64Range(const char *s, int len, int *consumed)
{
    unsigned long long v = 0;
    int i = 0;
    while (i < len && s[i] >= '0' && s[i] <= '9')
    {
        v = v * 10ULL + (unsigned long long)(s[i] - '0');
        i++;
    }
    if (consumed)
        *consumed = i;
    return v;
}

static bool ParseContentRangeHeader(const char *hdr, int hdrLen,
                                    unsigned long long *outStart,
                                    unsigned long long *outEnd,
                                    unsigned long long *outTotal)
{
    int valLen = 0;
    const char *val = FindHeaderValueCI(hdr, hdrLen, "Content-Range", &valLen);
    if (!val || valLen < 10)
        return false;

    // Expected: "bytes <start>-<end>/<total>"
    if (valLen < 6 || !EqualsNoCase(val, 6, "bytes "))
        return false;

    int pos = 6;
    while (pos < valLen && val[pos] == ' ')
        pos++;

    int n1 = 0;
    unsigned long long rStart = ParseU64Range(val + pos, valLen - pos, &n1);
    if (n1 == 0)
        return false;
    pos += n1;
    if (pos >= valLen || val[pos] != '-')
        return false;
    pos++;

    int n2 = 0;
    unsigned long long rEnd = ParseU64Range(val + pos, valLen - pos, &n2);
    if (n2 == 0)
        return false;
    pos += n2;
    if (pos >= valLen || val[pos] != '/')
        return false;
    pos++;

    if (pos >= valLen || val[pos] == '*')
        return false;

    int n3 = 0;
    unsigned long long rTotal = ParseU64Range(val + pos, valLen - pos, &n3);
    if (n3 == 0 || rStart > rEnd || rEnd >= rTotal)
        return false;

    *outStart = rStart;
    *outEnd = rEnd;
    *outTotal = rTotal;
    return true;
}

static unsigned long long ParseContentLengthCI(const char *hdr, int hdrLen)
{
    int valLen = 0;
    const char *val = FindHeaderValueCI(hdr, hdrLen, "Content-Length", &valLen);
    if (!val || valLen <= 0)
        return 0;
    int n = 0;
    return ParseU64Range(val, valLen, &n);
}


// ============================================================================
// Direct-to-Part Multi-Stream HTTP Range downloader
// Splits large archives directly into FATX-safe .001/.002/.003 parts (<=3.75GB)
// with 1 long-lived HTTP Range request per part, zero merge step, zero extra
// disk space, and exact byte-level resume per part.
// ============================================================================
static const int DIRECT_PART_MAX_WORKERS = 3;
static const int DIRECT_PART_MAX_PARTS = 16;
static const unsigned long long DIRECT_PART_MIN_TOTAL = 16ULL * 1024ULL * 1024ULL;

struct DirectPartDesc
{
    char path[512];
    unsigned long long startOffset;
    unsigned long long expectedLen;
    unsigned long long bytesDone;
    bool claimed;
    bool finished;
};

struct DirectPartState
{
    CRITICAL_SECTION cs;
    const char *ip;
    const char *domain;
    const char *path;
    const char *extraHeaders;

    unsigned long long totalLength;
    int numParts;
    DirectPartDesc parts[DIRECT_PART_MAX_PARTS];

    unsigned long long liveBytesTotal;
    volatile int activeWorkerLimit;
    volatile int burstReconnects;
    unsigned long long lastBurstResetBytes;
    DWORD lastReconnectTick;
    bool autoTune;
    volatile bool abortFlag;
    volatile bool canceledFlag;
    volatile bool pausedFlag;
};

static bool IsConsoleOnWifi()
{
    return ((XNetGetEthernetLinkStatus() & XNET_ETHERNET_LINK_WIRELESS) != 0);
}

// Returns 0 for auto, or 1..DIRECT_PART_MAX_WORKERS if explicitly configured in game:\settings.txt
static int ReadDownloadStreamsSetting()
{
    FILE *f = fopen("game:\\settings.txt", "r");
    if (!f) return 0;
    char line[256];
    int val = 0;
    while (fgets(line, sizeof(line), f))
    {
        line[strcspn(line, "\r\n")] = '\0';
        if (_strnicmp(line, "download-streams=", 17) == 0)
        {
            const char *v = line + 17;
            while (*v == ' ' || *v == '\t') ++v;
            if (_stricmp(v, "auto") == 0) { val = 0; }
            else
            {
                int n = atoi(v);
                if (n >= 1 && n <= DIRECT_PART_MAX_WORKERS) val = n;
            }
            break;
        }
    }
    fclose(f);
    return val;
}

struct DirectPartWorkerArgs
{
    DirectPartState *state;
    int workerId;
};

static bool DirectWaitIfPaused(DirectPartState *st)
{
    while (st->pausedFlag && !st->abortFlag)
    {
        Sleep(100);
    }
    return !st->abortFlag;
}

static void DirectSleepInterruptible(DirectPartState *st, int totalMs)
{
    int elapsed = 0;
    while (elapsed < totalMs && !st->abortFlag)
    {
        Sleep(100);
        elapsed += 100;
    }
}

static bool ReadDirectPartsResumeFile(const std::string &baseFilename,
                                      unsigned long long *outTotal,
                                      int *outNumParts)
{
    std::string rpath = baseFilename + ".resume";
    FILE *f = fopen(rpath.c_str(), "r");
    if (!f) return false;
    char tag[16] = {0};
    unsigned long long t = 0;
    int np = 0;
    int n = fscanf(f, "%15s %I64u %d", tag, &t, &np);
    fclose(f);
    if (n != 3 || strcmp(tag, "PARTS") != 0 || t == 0 || np < 2 || np > DIRECT_PART_MAX_PARTS)
        return false;
    *outTotal = t;
    *outNumParts = np;
    return true;
}

static void WriteDirectPartsResumeFile(const std::string &baseFilename,
                                       unsigned long long total,
                                       int numParts)
{
    std::string rpath = baseFilename + ".resume";
    FILE *f = fopen(rpath.c_str(), "w");
    if (!f) return;
    fprintf(f, "PARTS %I64u %d\n", total, numParts);
    fflush(f);
    fclose(f);
}

static DWORD WINAPI DirectPartWorkerProc(LPVOID param)
{
    DirectPartWorkerArgs *args = (DirectPartWorkerArgs *)param;
    DirectPartState *st = args->state;
    int workerId = args->workerId;

    const size_t READ_BUF_SIZE = 64 * 1024;
    const size_t FILE_BUF_SIZE = 2 * 1024 * 1024;

    char *readBuf = (char *)malloc(READ_BUF_SIZE);
    char *hdrBuf = (char *)malloc(16 * 1024);
    char *fileBuf = (char *)malloc(FILE_BUF_SIZE);
    if (!readBuf || !hdrBuf || !fileBuf)
    {
        if (readBuf) free(readBuf);
        if (hdrBuf) free(hdrBuf);
        if (fileBuf) free(fileBuf);
        EnterCriticalSection(&st->cs);
        st->abortFlag = true;
        LeaveCriticalSection(&st->cs);
        return 1;
    }

    if (workerId > 0)
        DirectSleepInterruptible(st, workerId * 500);

    while (!st->abortFlag)
    {
        if (workerId >= st->activeWorkerLimit)
            break;

        int myPart = -1;
        EnterCriticalSection(&st->cs);
        for (int i = 0; i < st->numParts; ++i)
        {
            if (!st->parts[i].claimed && !st->parts[i].finished)
            {
                st->parts[i].claimed = true;
                myPart = i;
                break;
            }
        }
        LeaveCriticalSection(&st->cs);

        if (myPart < 0)
            break;

        DirectPartDesc *part = &st->parts[myPart];
        if (part->bytesDone >= part->expectedLen)
        {
            part->finished = true;
            continue;
        }

        FILE *f = fopen(part->path, part->bytesDone > 0 ? "ab" : "wb");
        if (!f)
        {
            EnterCriticalSection(&st->cs);
            st->abortFlag = true;
            LeaveCriticalSection(&st->cs);
            break;
        }
        setvbuf(f, fileBuf, _IOFBF, FILE_BUF_SIZE);

        int consecutiveFails = 0;
        unsigned long long bytesSinceFlush = 0;

        while (part->bytesDone < part->expectedLen && !st->abortFlag)
        {
            if (!DirectWaitIfPaused(st))
                break;

            unsigned long long reqStart = part->startOffset + part->bytesDone;
            unsigned long long reqEnd = part->startOffset + part->expectedLen - 1ULL;
            unsigned long long reqExpected = reqEnd - reqStart + 1ULL;

            char rangeHdr[96];
            _snprintf(rangeHdr, sizeof(rangeHdr), "Range: bytes=%I64u-%I64u\r\n", reqStart, reqEnd);
            rangeHdr[sizeof(rangeHdr) - 1] = '\0';

            std::string req = "GET " + std::string(st->path) + " HTTP/1.1\r\n"
                              "Host: " + std::string(st->domain) + "\r\n"
                              "User-Agent: X Store/" CURRENT_VERSION " (Xbox 360)\r\n"
                              "Accept: */*\r\n"
                              "Accept-Encoding: identity, *;q=0\r\n"
                              + std::string(rangeHdr) +
                              "Connection: close\r\n"
                              + std::string(st->extraHeaders) + "\r\n";

            XboxTLSContext ctx;
            memset(&ctx, 0, sizeof(ctx));
            bool okConn = XboxTLS_CreateContext(&ctx, st->domain) &&
                          addTrustAnchors(&ctx) == EXIT_SUCCESS &&
                          XboxTLS_Connect(&ctx, st->ip, st->domain, 443);
            if (!okConn)
            {
                XboxTLS_Free(&ctx);
                if (++consecutiveFails >= 20)
                {
                    EnterCriticalSection(&st->cs);
                    st->abortFlag = true;
                    LeaveCriticalSection(&st->cs);
                    break;
                }
                int waitMs = consecutiveFails * 2000;
                if (waitMs > 15000) waitMs = 15000;
                DirectSleepInterruptible(st, waitMs);
                continue;
            }

            if (XboxTLS_Write(&ctx, req.c_str(), (int)req.size()) != (int)req.size())
            {
                XboxTLS_Free(&ctx);
                if (++consecutiveFails >= 20)
                {
                    EnterCriticalSection(&st->cs);
                    st->abortFlag = true;
                    LeaveCriticalSection(&st->cs);
                    break;
                }
                int waitMs = consecutiveFails * 2000;
                if (waitMs > 15000) waitMs = 15000;
                DirectSleepInterruptible(st, waitMs);
                continue;
            }

            int hdrLen = 0;
            int hdrEnd = -1;
            while (hdrEnd < 0 && hdrLen < (16 * 1024) && !st->abortFlag)
            {
                int r = XboxTLS_Read(&ctx, hdrBuf + hdrLen, (16 * 1024) - hdrLen);
                if (r <= 0)
                    break;
                hdrLen += r;
                hdrEnd = FindHeaderEnd(hdrBuf, hdrLen);
            }

            int status = (hdrEnd > 0) ? (int)parseStatus(hdrBuf, (size_t)hdrEnd) : 0;
            unsigned long long crStart = 0, crEnd = 0, crTotal = 0;
            bool valid206 = (status == 206 &&
                             ParseContentRangeHeader(hdrBuf, hdrEnd, &crStart, &crEnd, &crTotal) &&
                             crStart == reqStart && crTotal == st->totalLength);

            if (!valid206)
            {
                XboxTLS_Free(&ctx);
                if (++consecutiveFails >= 20)
                {
                    EnterCriticalSection(&st->cs);
                    st->abortFlag = true;
                    LeaveCriticalSection(&st->cs);
                    break;
                }
                int waitMs = (status == 429 || status == 503) ? 10000 : (consecutiveFails * 2000);
                if (waitMs > 15000) waitMs = 15000;
                DirectSleepInterruptible(st, waitMs);
                continue;
            }

            // Write any initial body bytes that arrived in the header buffer
            unsigned long long streamGot = 0;
            int initBodyLen = hdrLen - hdrEnd;
            if (initBodyLen > 0)
            {
                if ((unsigned long long)initBodyLen > reqExpected)
                    initBodyLen = (int)reqExpected;
                if (fwrite(hdrBuf + hdrEnd, 1, (size_t)initBodyLen, f) != (size_t)initBodyLen)
                {
                    XboxTLS_Free(&ctx);
                    EnterCriticalSection(&st->cs);
                    st->abortFlag = true;
                    LeaveCriticalSection(&st->cs);
                    break;
                }
                streamGot += (unsigned long long)initBodyLen;
                part->bytesDone += (unsigned long long)initBodyLen;
                bytesSinceFlush += (unsigned long long)initBodyLen;
                EnterCriticalSection(&st->cs);
                st->liveBytesTotal += (unsigned long long)initBodyLen;
                LeaveCriticalSection(&st->cs);
            }

            // Stream the rest of this part directly to disk
            while (streamGot < reqExpected && !st->abortFlag)
            {
                if (st->pausedFlag)
                {
                    fflush(f);
                    bytesSinceFlush = 0;
                    if (!DirectWaitIfPaused(st))
                        break;
                }

                unsigned long long rem = reqExpected - streamGot;
                int want = (rem > (unsigned long long)READ_BUF_SIZE) ? (int)READ_BUF_SIZE : (int)rem;
                int r = XboxTLS_Read(&ctx, readBuf, want);
                if (r <= 0)
                    break;

                if (fwrite(readBuf, 1, (size_t)r, f) != (size_t)r)
                {
                    EnterCriticalSection(&st->cs);
                    st->abortFlag = true;
                    LeaveCriticalSection(&st->cs);
                    break;
                }

                streamGot += (unsigned long long)r;
                part->bytesDone += (unsigned long long)r;
                bytesSinceFlush += (unsigned long long)r;

                EnterCriticalSection(&st->cs);
                st->liveBytesTotal += (unsigned long long)r;
                LeaveCriticalSection(&st->cs);

                // Reset failure counter once we make real progress on this connection
                if (streamGot >= 256ULL * 1024ULL)
                    consecutiveFails = 0;

                if (bytesSinceFlush >= 4ULL * 1024ULL * 1024ULL)
                {
                    fflush(f);
                    bytesSinceFlush = 0;
                }
            }

            fflush(f);
            bytesSinceFlush = 0;
            XboxTLS_Free(&ctx);

            if (part->bytesDone < part->expectedLen && !st->abortFlag)
            {
                bool shouldYield = false;
                EnterCriticalSection(&st->cs);
                DWORD nowTick = GetTickCount();
                // Reset burst counter if >= 25 MB flowed cleanly or >= 60s elapsed since last reconnect
                if ((st->liveBytesTotal - st->lastBurstResetBytes) >= (25ULL * 1024ULL * 1024ULL) ||
                    (st->lastReconnectTick != 0 && (nowTick - st->lastReconnectTick) >= 60000U))
                {
                    st->burstReconnects = 0;
                    st->lastBurstResetBytes = st->liveBytesTotal;
                }
                st->lastReconnectTick = nowTick;
                st->burstReconnects++;
                if (st->autoTune && st->burstReconnects >= 5)
                {
                    if (st->activeWorkerLimit > 2)
                    {
                        st->activeWorkerLimit = 2;
                        st->burstReconnects = 0;
                        st->lastBurstResetBytes = st->liveBytesTotal;
                        log_printf("Adaptive throttle: sustained drops -> stepping down to 2 streams\n");
                    }
                    else if (st->activeWorkerLimit > 1)
                    {
                        st->activeWorkerLimit = 1;
                        st->burstReconnects = 0;
                        st->lastBurstResetBytes = st->liveBytesTotal;
                        log_printf("Adaptive throttle: sustained drops -> stepping down to 1 stream\n");
                    }
                }
                if (workerId >= st->activeWorkerLimit)
                    shouldYield = true;
                LeaveCriticalSection(&st->cs);

                if (shouldYield)
                    break;

                if (++consecutiveFails >= 20)
                {
                    EnterCriticalSection(&st->cs);
                    st->abortFlag = true;
                    LeaveCriticalSection(&st->cs);
                    break;
                }
                int waitMs = consecutiveFails * 2000;
                if (waitMs > 15000) waitMs = 15000;
                DirectSleepInterruptible(st, waitMs);
            }
        }

        fflush(f);
        fclose(f);
        EnterCriticalSection(&st->cs);
        if (part->bytesDone >= part->expectedLen)
            part->finished = true;
        else
            part->claimed = false; // Hand off unfinished part to remaining active worker(s)
        LeaveCriticalSection(&st->cs);
    }

    free(readBuf);
    free(hdrBuf);
    free(fileBuf);
    return 0;
}

static int RunDirectPartDownload(const char *ip,
                                 const char *domain,
                                 const char *path,
                                 const char *extraHeaders,
                                 const std::string &filename,
                                 unsigned long long totalContentLength,
                                 void printFunction(const char *_format, ...))
{
    bool onWifi = IsConsoleOnWifi();
    int userStreams = ReadDownloadStreamsSetting();
    int targetWorkers = (userStreams > 0) ? userStreams : (onWifi ? 2 : DIRECT_PART_MAX_WORKERS);
    if (targetWorkers < 1) targetWorkers = 1;
    if (targetWorkers > DIRECT_PART_MAX_WORKERS) targetWorkers = DIRECT_PART_MAX_WORKERS;

    const unsigned long long MAX_PART_SIZE = MULTI_SPLIT_MAX_FILE_SIZE; // 0xF0000000 (3.75 GiB)
    int minParts = (int)((totalContentLength + MAX_PART_SIZE - 1ULL) / MAX_PART_SIZE);
    int numParts = (minParts > targetWorkers) ? minParts : targetWorkers;
    // Preserve existing resume part layout if resuming an interrupted download
    unsigned long long probeSavedTotal = 0;
    int probeSavedParts = 0;
    if (ReadDirectPartsResumeFile(filename, &probeSavedTotal, &probeSavedParts) &&
        probeSavedTotal == totalContentLength &&
        probeSavedParts >= minParts && probeSavedParts <= DIRECT_PART_MAX_PARTS)
    {
        numParts = probeSavedParts;
    }
    if (numParts > DIRECT_PART_MAX_PARTS)
        return -1;

    DirectPartState st;
    memset(&st, 0, sizeof(st));
    InitializeCriticalSection(&st.cs);
    st.ip = ip;
    st.domain = domain;
    st.path = path;
    st.extraHeaders = extraHeaders;
    st.totalLength = totalContentLength;
    st.numParts = numParts;
    st.activeWorkerLimit = targetWorkers;
    st.autoTune = (userStreams == 0);

    // Partition totalContentLength evenly across numParts (each <= 3.75 GiB)
    unsigned long long basePartLen = totalContentLength / (unsigned long long)numParts;
    unsigned long long remainder = totalContentLength % (unsigned long long)numParts;
    unsigned long long curOff = 0;

    char *partNameBuf = strdup(filename.c_str());
    if (!partNameBuf)
    {
        DeleteCriticalSection(&st.cs);
        return -1;
    }

    for (int i = 0; i < numParts; ++i)
    {
        strncpy(st.parts[i].path, partNameBuf, sizeof(st.parts[i].path) - 1);
        st.parts[i].path[sizeof(st.parts[i].path) - 1] = '\0';
        st.parts[i].startOffset = curOff;
        st.parts[i].expectedLen = basePartLen + ((i < (int)remainder) ? 1ULL : 0ULL);
        st.parts[i].bytesDone = 0;
        st.parts[i].claimed = false;
        st.parts[i].finished = false;
        curOff += st.parts[i].expectedLen;

        if (i + 1 < numParts && !IncrementSplitFilename(partNameBuf))
        {
            free(partNameBuf);
            DeleteCriticalSection(&st.cs);
            return -1;
        }
    }
    free(partNameBuf);

    // Check for existing resumable state (either PARTS format or legacy Faster5/6 chunk resume)
    unsigned long long savedTotal = 0;
    int savedNumParts = 0;
    unsigned long long legacyTotal = 0, legacyCommitted = 0;
    unsigned int legacyChunkSize = 0;
    unsigned long long resumeBytes = 0;

    if (ReadDirectPartsResumeFile(filename, &savedTotal, &savedNumParts) &&
        savedTotal == totalContentLength && savedNumParts == numParts)
    {
        for (int i = 0; i < numParts; ++i)
        {
            unsigned long long diskSz = 0;
            if (GetWin32FileSize64(st.parts[i].path, &diskSz) && diskSz <= st.parts[i].expectedLen)
            {
                st.parts[i].bytesDone = diskSz;
                if (diskSz == st.parts[i].expectedLen)
                    st.parts[i].finished = true;
                resumeBytes += diskSz;
            }
            else if (diskSz > st.parts[i].expectedLen)
            {
                remove(st.parts[i].path);
            }
        }
    }
    else if (ReadMultiResumeFile(filename, &legacyTotal, &legacyChunkSize, &legacyCommitted) &&
             legacyTotal == totalContentLength && legacyCommitted > 0 &&
             legacyCommitted <= st.parts[0].expectedLen)
    {
        unsigned long long diskSz = 0;
        if (GetWin32FileSize64(st.parts[0].path, &diskSz) && diskSz >= legacyCommitted &&
            TruncateWin32File64(st.parts[0].path, legacyCommitted))
        {
            st.parts[0].bytesDone = legacyCommitted;
            resumeBytes = legacyCommitted;
            for (int i = 1; i < numParts; ++i)
                remove(st.parts[i].path);
        }
    }
    else
    {
        for (int i = 0; i < numParts; ++i)
            remove(st.parts[i].path);
    }

    WriteDirectPartsResumeFile(filename, totalContentLength, numParts);
    st.liveBytesTotal = resumeBytes;
    st.lastBurstResetBytes = resumeBytes;

    int numWorkers = (numParts < targetWorkers) ? numParts : targetWorkers;
    const char *linkLabel = onWifi ? "Wi-Fi" : "Ethernet";
    if (resumeBytes > 0)
    {
        char humanRes[64] = "", humanTot[64] = "";
        FormatBytes(resumeBytes, humanRes, sizeof(humanRes));
        FormatBytes(totalContentLength, humanTot, sizeof(humanTot));
        printFunction("Resuming direct-to-part download at %s / %s (%d streams, %d parts, %s)\n",
                      humanRes, humanTot, numWorkers, numParts, linkLabel);
    }
    else
    {
        printFunction("Direct-to-part fast mode enabled (%d streams, %d parts, %s)\n", numWorkers, numParts, linkLabel);
    }
    dprintf("If you wish to pause your download, press the Start button\n");

    HANDLE workerThreads[DIRECT_PART_MAX_WORKERS] = {0};
    DirectPartWorkerArgs workerArgs[DIRECT_PART_MAX_WORKERS];
    static const DWORD kHwThreads[DIRECT_PART_MAX_WORKERS] = { 2, 4, 3 };

    for (int w = 0; w < numWorkers; ++w)
    {
        workerArgs[w].state = &st;
        workerArgs[w].workerId = w;
        workerThreads[w] = CreateThread(NULL, 128 * 1024, DirectPartWorkerProc, &workerArgs[w], CREATE_SUSPENDED, NULL);
        if (workerThreads[w])
        {
            XSetThreadProcessor(workerThreads[w], kHwThreads[w]);
            ResumeThread(workerThreads[w]);
        }
        else
        {
            st.abortFlag = true;
        }
    }

    unsigned long long beginTime = (getClockLong() * 1000ULL) / CLOCKS_PER_SEC;
    unsigned long long startTime = beginTime;
    unsigned long long lastBytesReported = resumeBytes;
    int responseCode = 200;

    XINPUT_STATE padState;
    ZeroMemory(&padState, sizeof(padState));

    while (!st.abortFlag)
    {
        // Check if all workers have exited
        DWORD waitRes = WaitForMultipleObjects((DWORD)numWorkers, workerThreads, TRUE, 50);
        if (waitRes == WAIT_OBJECT_0)
            break;

        // Poll controller for Pause (Start) / Cancel (B while paused)
        if (!SaverIsQueueOverlayBlockingInput() && XInputGetState(0, &padState) == ERROR_SUCCESS)
        {
            if (padState.Gamepad.wButtons & XINPUT_GAMEPAD_START)
            {
                st.pausedFlag = true;
                dprintf("\nDownload paused. Press Start to resume, or B to cancel the download\nIf you pause for too long, the download may fail to resume\n");
                while (padState.Gamepad.wButtons & XINPUT_GAMEPAD_START)
                {
                    Sleep(50);
                    if (XInputGetState(0, &padState) != ERROR_SUCCESS)
                        break;
                }

                while (st.pausedFlag)
                {
                    ZeroMemory(&padState, sizeof(padState));
                    if (XInputGetState(0, &padState) == ERROR_SUCCESS)
                    {
                        if (padState.Gamepad.wButtons & XINPUT_GAMEPAD_START)
                        {
                            st.pausedFlag = false;
                            dprintf("Resuming download\n");
                            while (padState.Gamepad.wButtons & XINPUT_GAMEPAD_START)
                            {
                                Sleep(50);
                                if (XInputGetState(0, &padState) != ERROR_SUCCESS)
                                    break;
                            }
                        }
                        else if (padState.Gamepad.wButtons & XINPUT_GAMEPAD_B)
                        {
                            dprintf("Download Canceled\n");
                            st.canceledFlag = true;
                            st.abortFlag = true;
                            st.pausedFlag = false;
                            responseCode = -67;
                            break;
                        }
                    }
                    Sleep(100);
                }
            }
        }

        if (st.abortFlag)
            break;

        unsigned long long endTime = (getClockLong() * 1000ULL) / CLOCKS_PER_SEC;
        if (endTime - startTime >= 3000)
        {
            unsigned long long curLive = 0;
            EnterCriticalSection(&st.cs);
            curLive = st.liveBytesTotal;
            LeaveCriticalSection(&st.cs);
            if (curLive > totalContentLength)
                curLive = totalContentLength;

            unsigned long long dt = endTime - startTime;
            unsigned long long totalDt = endTime - beginTime;
            if (dt > 0 && totalDt > 0 && curLive > resumeBytes)
            {
                unsigned long long deltaBytes = (curLive >= lastBytesReported) ? (curLive - lastBytesReported) : 0;
                unsigned long long sessionBytes = curLive - resumeBytes;
                unsigned long long downloadSpeed = (deltaBytes * 1000ULL) / dt;
                unsigned long long avgSpeed = (sessionBytes * 1000ULL) / totalDt;
                unsigned long long bytesRemaining = (totalContentLength > curLive) ? (totalContentLength - curLive) : 0;
                unsigned long long timeRemaining = (avgSpeed > 0) ? (bytesRemaining / avgSpeed) : 0;

                char humanDown[64] = "", humanTotal[64] = "", humanSpd[64] = "", humanAvg[64] = "";
                FormatBytes(curLive, humanDown, sizeof(humanDown));
                FormatBytes(totalContentLength, humanTotal, sizeof(humanTotal));
                FormatBytes(downloadSpeed, humanSpd, sizeof(humanSpd));
                FormatBytes(avgSpeed, humanAvg, sizeof(humanAvg));

                printFunction("Downloaded %s out of %s, Speed: %s/s, Average: %s/s, Time %llu s, Time Remaining %llu:%llu:%llu s\n",
                              humanDown, humanTotal, humanSpd, humanAvg,
                              totalDt / 1000ULL,
                              timeRemaining / 3600ULL, (timeRemaining / 60ULL) % 60ULL, timeRemaining % 60ULL);
                static unsigned int directStatusTick = 0;
                if (s_activeDownloadTitle && *s_activeDownloadTitle && (++directStatusTick % 5 == 0))
                {
                    char qTag[32] = {0};
                    SaverGetQueueTag(qTag, sizeof(qTag));
                    printFunction("[Downloading: %s%s]\n", qTag, s_activeDownloadTitle);
                }
            }
            startTime = endTime;
            lastBytesReported = curLive;
        }
    }

    for (int w = 0; w < numWorkers; ++w)
    {
        if (workerThreads[w])
        {
            WaitForSingleObject(workerThreads[w], INFINITE);
            CloseHandle(workerThreads[w]);
        }
    }
    DeleteCriticalSection(&st.cs);

    if (st.canceledFlag)
        return -67;
    if (st.abortFlag)
    {
        ERROR("Direct-to-part download failed");
        return -1;
    }

    // Final exact-size verification on every part before declaring success
    for (int i = 0; i < numParts; ++i)
    {
        unsigned long long diskSz = 0;
        if (!GetWin32FileSize64(st.parts[i].path, &diskSz) || diskSz != st.parts[i].expectedLen)
        {
            ERROR("Direct-to-part size verification failed");
            return -1;
        }
    }

    remove((filename + ".resume").c_str());
    std::cout << "Download Complete\n";
    return responseCode;
}

int downloadFileHTTPS(const std::string URL, const std::string fileName, char *dataBuffer, unsigned long long *outputBufferSize, bool downloadIntoFile, void printFunction(const char *_format, ...),
                        std::map<std::string, std::string> headers, const char *activeTitle)
{
    s_activeDownloadTitle = activeTitle;
    char *domain;
    char *path;

    int httpStatus = 0;

    std::string request;
    std::string extraHeaders;

    printFunction("Attempting to download: %s\n", URL.c_str());

    if ((domain = (char *)malloc(URL.length() + 1)) == NULL)
    {
        ERROR("MALLOC failed");
        return false;
    }
    if ((path = (char *)malloc(URL.length() + 1)) == NULL)
    {
        ERROR("MALLOC failed");
        free(domain);
        return false;
    }

    if (parseURL(URL.c_str(), domain, path) != 0)
    {
        std::cout << "ERROR parsing URL\n\n";
        free(domain);
        free(path);
        return false;
    }

    // Step 1: Network stack setup
    XNetStartupParams xnsp = {0};
    xnsp.cfgSizeOfStruct = sizeof(xnsp);
    xnsp.cfgFlags = XNET_STARTUP_BYPASS_SECURITY;
    if (XNetStartup(&xnsp) != 0)
    {
        ERROR("Couldn't initialize network stack");
        free(domain);
        free(path);
        return false;
    }

    WSADATA wsadata;
    if (WSAStartup(MAKEWORD(2, 2), &wsadata) != 0)
    {
        ERROR("Couldn't start WSA");
        XNetCleanup();
        free(domain);
        free(path);
        return false;
    }

    // Step 2: Create TLS context
    XboxTLSContext ctx;
    if (!XboxTLS_CreateContext(&ctx, domain))
    {
        ERROR("Couldn't create TLS context");
        XNetCleanup();
        WSACleanup();
        free(domain);
        free(path);
        return false;
    }

    if (addTrustAnchors(&ctx) != EXIT_SUCCESS)
    {
        ERROR("Couldn't add trust anchor");
        XboxTLS_Free(&ctx);
        WSACleanup();
        XNetCleanup();

        free(domain);
        free(path);
        return false;
    }

    // Step 4: DNS resolution
    printFunction("Resolving DNS\n");
    char ip[64] = {0};

    for (int i = 0; i < 5; i++) // try DNS 5 times until it works.
    {
        if (ip[0] != '\0')
        {
            break;
        }

        ip[0] = '\0';

        if (searchDnsCache(domain, ip, sizeof(ip)) == 0)
        {
            log_printf("Found cached DNS record: %s -> %s\n", domain, ip);
            break; // found a cached DNS address.
        }

        if (ResolveDNS(domain, ip, sizeof(ip)))
        {
            printFunction("Init: DNS resolved %s -> %s\n", domain, ip);
            // now write cache
            writeDnsCache(domain, ip);
            break;
        }

        printFunction("Failed to resolve %s\n", domain);

        WSACleanup();
        XNetCleanup();

        XNetStartup(&xnsp);
        WSAStartup(MAKEWORD(2, 2), &wsadata);
        Sleep(3000);
    }

    if (ip[0] == 0)
    {
        ERROR("Failed to resolve DNS");
        goto downloadFailed;
    }

    log_printf("Attempting to connect to server over TLS 1.2\n\n");
    // Step 5: Connect + TLS handshake
    if (!XboxTLS_Connect(&ctx, ip, domain, 443))
    {
        log_printf("TLS connection failed\n");
        clearDnsCache();
        goto downloadFailed;
    }

    // Step 6: Send GET request
    bool hasCustomRange = false;

    for (std::map<std::string, std::string>::const_iterator it = headers.begin(); it != headers.end() && !headers.empty(); ++it)
    {
        if (!ValidPostHeaderName(it->first) || !ValidPostHeaderValue(it->second))
        {
            dprintf("Invalid HTTP request header.\n");
            return false;
        }
        std::string name = PostHeaderName(it->first);
        if (name == "transfer-encoding")
        {
            dprintf("Request Transfer-Encoding is not supported.\n");
            return false;
        }
        if (name == "host" || name == "content-length" || name == "connection" ||
            name == "user-agent" || name == "accept" || name == "accept-encoding" ||
            name == "connection")
            continue;
        if (name == "range")
            hasCustomRange = true;

        extraHeaders += it->first + ": " + it->second + "\r\n";
    }

    bool tryDirectPartProbe = downloadIntoFile && !hasCustomRange && endsWith(fileName, std::string(".001"));

    printFunction("Request: formatting\n");
    if (tryDirectPartProbe)
    {
        request = "GET " + std::string(path) + " HTTP/1.1\r\n"
                               "Host: " + std::string(domain) + "\r\n"
                               "User-Agent: X Store/" CURRENT_VERSION " (Xbox 360)\r\n"
                               "Accept: */*\r\n"
                               "Accept-Encoding: identity, *;q=0\r\n"
                               "Range: bytes=0-0\r\n"
                               "Connection: close\r\n"
                               + extraHeaders + "\r\n";
    }
    else
    {
        request = "GET " + std::string(path) + " HTTP/1.1\r\n"
                               "Host: " + std::string(domain) + "\r\n"
                               "User-Agent: X Store/" CURRENT_VERSION " (Xbox 360)\r\n"
                               "Accept: */*\r\n"
                               "Accept-Encoding: identity, *;q=0\r\n"
                               "Connection: close\r\n"
                               + extraHeaders + "\r\n";
    }

    #ifdef VERBOSE_DEBUG
    log_printf("Request %s\n", request.c_str());
    #endif

    const int requestLen = (int)request.length();
    printFunction("Request: formatted %d bytes\n", requestLen);
    printFunction("Request: sending\n");
    if (XboxTLS_Write(&ctx, request.c_str(), requestLen) < 0)
    {
        ERROR("Failed to send HTTPS request");
        goto downloadFailed;
    }
    printFunction("Request: send OK\n");

    // Step 7: Read and print response
    if (downloadIntoFile)
    {
        if (tryDirectPartProbe)
        {
            char *probeBuf = (char *)malloc(16 * 1024);
            if (!probeBuf)
            {
                ERROR("MALLOC failed");
                goto downloadFailed;
            }
            int probeLen = 0;
            int probeHdrEnd = -1;
            int probeStatus = 0;
            bool probeReadyToRead = true;
            const int maxProbeAttempts = 5;
            for (int probeAttempt = 1; probeAttempt <= maxProbeAttempts; ++probeAttempt)
            {
                probeLen = 0;
                probeHdrEnd = -1;
                probeStatus = 0;
                if (probeReadyToRead)
                {
                    while (probeHdrEnd < 0 && probeLen < (16 * 1024))
                    {
                        int pr = XboxTLS_Read(&ctx, probeBuf + probeLen, (16 * 1024) - probeLen);
                        if (pr <= 0)
                            break;
                        probeLen += pr;
                        probeHdrEnd = FindHeaderEnd(probeBuf, probeLen);
                    }
                }

                if (probeHdrEnd > 0)
                    probeStatus = (int)parseStatus(probeBuf, (size_t)probeHdrEnd);

                bool transientProbeErr = (probeHdrEnd <= 0) ||
                                         (probeStatus == 408 || probeStatus == 429 ||
                                          probeStatus == 500 || probeStatus == 502 ||
                                          probeStatus == 503 || probeStatus == 504);

                if (!transientProbeErr || probeAttempt >= maxProbeAttempts)
                    break;

                int waitMs = (probeStatus == 429 || probeStatus == 503) ? 6000 : (probeAttempt * 2000);
                if (waitMs > 10000) waitMs = 10000;
                printFunction("Transient HTTP %d on probe (attempt %d/%d) - retrying in %ds...\n",
                              probeStatus, probeAttempt, maxProbeAttempts, waitMs / 1000);

                XboxTLS_Free(&ctx);
                memset(&ctx, 0, sizeof(ctx));
                probeReadyToRead = false;
                Sleep(waitMs);

                if (!XboxTLS_CreateContext(&ctx, domain) ||
                    addTrustAnchors(&ctx) != EXIT_SUCCESS ||
                    !XboxTLS_Connect(&ctx, ip, domain, 443))
                {
                    printFunction("Probe reconnect failed (attempt %d/%d)\n", probeAttempt + 1, maxProbeAttempts);
                    clearDnsCache();
                    continue;
                }
                if (XboxTLS_Write(&ctx, request.c_str(), requestLen) < 0)
                {
                    printFunction("Probe resend failed (attempt %d/%d)\n", probeAttempt + 1, maxProbeAttempts);
                    continue;
                }
                probeReadyToRead = true;
            }

            if (!probeReadyToRead && probeHdrEnd <= 0)
            {
                free(probeBuf);
                ERROR("Failed to reconnect for HTTPS probe");
                goto downloadFailed;
            }

            if (probeHdrEnd > 0)
            {
                unsigned long long rStart = 0, rEnd = 0, rTotal = 0;
                if (probeStatus == 206 &&
                    ParseContentRangeHeader(probeBuf, probeHdrEnd, &rStart, &rEnd, &rTotal) &&
                    rTotal >= DIRECT_PART_MIN_TOTAL)
                {
                    free(probeBuf);
                    XboxTLS_Free(&ctx);
                    memset(&ctx, 0, sizeof(ctx));

                    httpStatus = RunDirectPartDownload(ip, domain, path, extraHeaders.c_str(),
                                                       fileName, rTotal, printFunction);
                    if (httpStatus != 200)
                    {
                        if (httpStatus != -67)
                            ERROR("Failed to download data over HTTPS");
                        goto downloadFailed;
                    }
                    goto downloadCleanupOk;
                }
                else if (probeStatus == 206 || probeStatus == 416)
                {
                    // Small file (<16 MB) or 0-byte file: reconnect once with standard GET
                    free(probeBuf);
                    XboxTLS_Free(&ctx);
                    memset(&ctx, 0, sizeof(ctx));
                    if (!XboxTLS_CreateContext(&ctx, domain) ||
                        addTrustAnchors(&ctx) != EXIT_SUCCESS ||
                        !XboxTLS_Connect(&ctx, ip, domain, 443))
                    {
                        ERROR("Failed to reconnect for standard GET");
                        goto downloadFailed;
                    }
                    request = "GET " + std::string(path) + " HTTP/1.1\r\n"
                                           "Host: " + std::string(domain) + "\r\n"
                                           "User-Agent: X Store/" CURRENT_VERSION " (Xbox 360)\r\n"
                                           "Accept: */*\r\n"
                                           "Accept-Encoding: identity, *;q=0\r\n"
                                           "Connection: close\r\n"
                                           + extraHeaders + "\r\n";
                    if (XboxTLS_Write(&ctx, request.c_str(), (int)request.length()) < 0)
                    {
                        ERROR("Failed to send HTTPS request");
                        goto downloadFailed;
                    }
                    if ((httpStatus = DumpResponse(&ctx, fileName, NULL, NULL, dataBuffer, outputBufferSize, printFunction)) != 200)
                    {
                        if (httpStatus != 302)
                            ERROR("Failed to download data over HTTPS");
                        goto downloadFailed;
                    }
                    goto downloadCleanupOk;
                }
            }

            // Fallback to existing single-connection DumpResponse (handles 200, 302, 404, 429, etc.)
            httpStatus = DumpResponse(&ctx, fileName, NULL, NULL, dataBuffer, outputBufferSize, printFunction, probeBuf, probeLen);
            free(probeBuf);
            if (httpStatus != 200)
            {
                if (httpStatus != 302)
                {
                    ERROR("Failed to download data over HTTPS");
                }
                goto downloadFailed;
            }
        }
        else if ((httpStatus = DumpResponse(&ctx, fileName, NULL, NULL, dataBuffer, outputBufferSize, printFunction)) != 200)
        {
            if (httpStatus != 302)
            {
                ERROR("Failed to download data over HTTPS");
            }
            goto downloadFailed;
        }
    }
    else
    {
        if ((httpStatus = DumpResponse(&ctx, "", dataBuffer, outputBufferSize, dataBuffer, outputBufferSize, printFunction)) != 200)
        {
            if (httpStatus != 302)
            {
                ERROR("Failed to download data over HTTPS");
            }
            goto downloadFailed;
        }
    }

downloadCleanupOk:
    // Step 8: Cleanup
    XboxTLS_Free(&ctx);
    WSACleanup();
    XNetCleanup();

    free(domain);
    free(path);

    return httpStatus;

downloadFailed:
    XboxTLS_Free(&ctx);
    WSACleanup();

    XNetCleanup();

    free(domain);
    free(path);

    return httpStatus;
}
