// entry point, signal handling, thread orchestration
#include <iostream>
#include <csignal>
#include "collectors/netlink_collector.h"

NetlinkCollector collector;

void signal_handler(int signum) {
  std::cout << "\n[!] Stopping Netlink collector...\n";
  collector.stop();
  exit(0);
}

int main() {
  std::signal(SIGINT, signal_handler);
  if(!collector.init()) {
    std::cerr << "Failed to initialize collector. Exiting.\n";    return 1;
    return 1;
  }

  collector.poll_events();


  return 0;
}