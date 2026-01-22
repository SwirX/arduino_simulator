/**
 * Serial.hpp - Arduino-compatible Serial class for simulation
 *
 * Provides a proper C++ class implementation that mimics Arduino's Serial
 * object. This replaces the previous C function-based implementation with a
 * cleaner OOP design.
 */

#ifndef SERIAL_HPP
#define SERIAL_HPP

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

// Buffer sizes (use different names to avoid macro conflicts)
constexpr size_t SERIAL_OUT_BUFFER_SIZE = 4096;
constexpr size_t SERIAL_IN_BUFFER_SIZE = 256;

/**
 * SerialPort - A class that emulates Arduino's Serial interface
 *
 * This class provides the same API as Arduino's Serial object,
 * making it possible to use the same code in simulation and on real hardware.
 */
class SerialPort {
public:
  // Print format bases
  static constexpr int DEC = 10;
  static constexpr int HEX = 16;
  static constexpr int OCT = 8;
  static constexpr int BIN = 2;

  SerialPort()
      : enabled_(false), baud_rate_(0), output_len_(0), input_head_(0),
        input_tail_(0) {
    output_buffer_[0] = '\0';
  }

  // -------------------------------------------------------------------------
  // Initialization
  // -------------------------------------------------------------------------

  void begin(long baud) {
    enabled_ = true;
    baud_rate_ = baud;
    output_len_ = 0;
    output_buffer_[0] = '\0';
    input_head_ = 0;
    input_tail_ = 0;
  }

  void end() { enabled_ = false; }

  // -------------------------------------------------------------------------
  // Print functions (no newline)
  // -------------------------------------------------------------------------

  size_t print(const char *str) {
    if (!str)
      return 0;
    return appendOutput(str);
  }

  size_t print(const std::string &str) { return print(str.c_str()); }

  size_t print(char c) {
    char buf[2] = {c, '\0'};
    return appendOutput(buf);
  }

  size_t print(int val, int base = DEC) {
    return printNumber(static_cast<long>(val), base);
  }

  size_t print(unsigned int val, int base = DEC) {
    return printNumber(static_cast<unsigned long>(val), base);
  }

  size_t print(long val, int base = DEC) { return printNumber(val, base); }

  size_t print(unsigned long val, int base = DEC) {
    return printNumber(val, base);
  }

  size_t print(double val, int decimals = 2) {
    return printFloat(val, decimals);
  }

  size_t print(float val, int decimals = 2) {
    return printFloat(static_cast<double>(val), decimals);
  }

  // -------------------------------------------------------------------------
  // Println functions (with newline)
  // -------------------------------------------------------------------------

  size_t println() { return appendOutput("\n"); }

  size_t println(const char *str) {
    size_t n = print(str);
    n += println();
    return n;
  }

  size_t println(const std::string &str) { return println(str.c_str()); }

  size_t println(char c) {
    size_t n = print(c);
    n += println();
    return n;
  }

  size_t println(int val, int base = DEC) {
    size_t n = print(val, base);
    n += println();
    return n;
  }

  size_t println(unsigned int val, int base = DEC) {
    size_t n = print(val, base);
    n += println();
    return n;
  }

  size_t println(long val, int base = DEC) {
    size_t n = print(val, base);
    n += println();
    return n;
  }

  size_t println(unsigned long val, int base = DEC) {
    size_t n = print(val, base);
    n += println();
    return n;
  }

  size_t println(double val, int decimals = 2) {
    size_t n = print(val, decimals);
    n += println();
    return n;
  }

  size_t println(float val, int decimals = 2) {
    return println(static_cast<double>(val), decimals);
  }

  // -------------------------------------------------------------------------
  // Input functions
  // -------------------------------------------------------------------------

  int available() const {
    if (!enabled_)
      return 0;
    int count = input_head_ - input_tail_;
    if (count < 0)
      count += SERIAL_IN_BUFFER_SIZE;
    return count;
  }

  int read() {
    if (!enabled_ || input_tail_ == input_head_) {
      return -1;
    }
    char c = input_buffer_[input_tail_];
    input_tail_ = (input_tail_ + 1) % SERIAL_IN_BUFFER_SIZE;
    return static_cast<int>(static_cast<unsigned char>(c));
  }

  int peek() const {
    if (!enabled_ || input_tail_ == input_head_) {
      return -1;
    }
    return static_cast<int>(
        static_cast<unsigned char>(input_buffer_[input_tail_]));
  }

  size_t write(uint8_t byte) {
    char buf[2] = {static_cast<char>(byte), '\0'};
    return appendOutput(buf);
  }

  size_t write(const uint8_t *buffer, size_t size) {
    size_t written = 0;
    for (size_t i = 0; i < size; i++) {
      written += write(buffer[i]);
    }
    return written;
  }

  void flush() {
    // In simulation, output is immediately available - no-op
  }

  // -------------------------------------------------------------------------
  // Operator overloads for convenient << style printing
  // -------------------------------------------------------------------------

  SerialPort &operator<<(const char *str) {
    print(str);
    return *this;
  }

  SerialPort &operator<<(const std::string &str) {
    print(str);
    return *this;
  }

  SerialPort &operator<<(char c) {
    print(c);
    return *this;
  }

  SerialPort &operator<<(int val) {
    print(val);
    return *this;
  }

  SerialPort &operator<<(long val) {
    print(val);
    return *this;
  }

  SerialPort &operator<<(float val) {
    print(val);
    return *this;
  }

  SerialPort &operator<<(double val) {
    print(val);
    return *this;
  }

  // -------------------------------------------------------------------------
  // Simulation control (for HAL access)
  // -------------------------------------------------------------------------

  const char *getOutput() const { return output_buffer_; }

  void clearOutput() {
    output_len_ = 0;
    output_buffer_[0] = '\0';
  }

  void injectInput(const char *str) {
    if (!enabled_ || !str)
      return;
    while (*str) {
      int next_head = (input_head_ + 1) % SERIAL_IN_BUFFER_SIZE;
      if (next_head == input_tail_)
        break; // Buffer full
      input_buffer_[input_head_] = *str;
      input_head_ = next_head;
      str++;
    }
  }

  bool isEnabled() const { return enabled_; }

  long getBaudRate() const { return baud_rate_; }

  // Explicit bool conversion for Arduino compatibility: if (Serial) { ... }
  explicit operator bool() const { return enabled_; }

private:
  size_t appendOutput(const char *str) {
    if (!enabled_ || !str)
      return 0;

    size_t len = std::strlen(str);
    size_t available_space = SERIAL_OUT_BUFFER_SIZE - output_len_ - 1;

    if (len > available_space) {
      len = available_space;
    }

    if (len > 0) {
      std::memcpy(output_buffer_ + output_len_, str, len);
      output_len_ += len;
      output_buffer_[output_len_] = '\0';
    }

    return len;
  }

  size_t printNumber(long val, int base) {
    char buf[34]; // Enough for 32-bit binary + sign + null
    char *ptr = buf + sizeof(buf) - 1;
    *ptr = '\0';

    bool negative = false;
    if (base == DEC && val < 0) {
      negative = true;
      val = -val;
    }

    unsigned long uval = static_cast<unsigned long>(val);

    do {
      unsigned long digit = uval % base;
      *--ptr = (digit < 10) ? ('0' + digit) : ('A' + digit - 10);
      uval /= base;
    } while (uval > 0);

    if (negative) {
      *--ptr = '-';
    }

    return appendOutput(ptr);
  }

  size_t printNumber(unsigned long val, int base) {
    char buf[34];
    char *ptr = buf + sizeof(buf) - 1;
    *ptr = '\0';

    do {
      unsigned long digit = val % base;
      *--ptr = (digit < 10) ? ('0' + digit) : ('A' + digit - 10);
      val /= base;
    } while (val > 0);

    return appendOutput(ptr);
  }

  size_t printFloat(double val, int decimals) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.*f", decimals, val);
    return appendOutput(buf);
  }

private:
  bool enabled_;
  long baud_rate_;

  char output_buffer_[SERIAL_OUT_BUFFER_SIZE];
  size_t output_len_;

  char input_buffer_[SERIAL_IN_BUFFER_SIZE];
  int input_head_;
  int input_tail_;
};

// Global Serial instance (defined in Serial.cpp)
extern SerialPort Serial;

#endif // SERIAL_HPP
