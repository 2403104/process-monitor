// Layer 1 — fork, exec, exit, uid change events
/*
Netlink: A special Linux socket that lets userspace programs talk directly to the kernel. You're using it to ask the kernel: "tell me every time a process is born or dies."
*/
#pragma once
#include<atomic>
#include<sys/types.h>

class NetlinkCollector {
public:
  NetlinkCollector();
  ~NetlinkCollector();

  /// @brief Setup the socket and tell the kernel we want process events
  bool init();

  /// @brief The main loop that blocks and waits for kernel messages
  void poll_events();

  /// @brief Signal the loop to stop
  void stop();
private:
  int nl_sock;
  std::atomic<bool> running;

  /// @brief Helper to send the "subscribe" message to the kernel
  bool subscribe_to_events(bool enable);
};