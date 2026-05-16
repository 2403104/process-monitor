#include "netlink_collector.h"
#include <iostream>
#include <cstring>
#include <unistd.h>
#include <sys/socket.h>
#include <linux/netlink.h>
#include <linux/connector.h>
#include <linux/cn_proc.h>

NetlinkCollector::NetlinkCollector(): nl_sock(-1), running(false) {}

NetlinkCollector::~NetlinkCollector() {
  stop();
}

bool NetlinkCollector::init() {
  // Create the netlink socket
  nl_sock = socket(PF_NETLINK, SOCK_DGRAM, NETLINK_CONNECTOR);
  if(nl_sock == -1) {
    std::cerr << "Error: Failed to create netlink socket." << std::endl;
    return false;
  }

  // Bind the socket
  struct sockaddr_nl sa_nl;
  memset(&sa_nl, 0, sizeof(sa_nl));
  sa_nl.nl_family = AF_NETLINK;
  sa_nl.nl_groups = CN_IDX_PROC;// we want the process events
  sa_nl.nl_pid = getpid();
  if(bind(nl_sock, (struct sockaddr*)&sa_nl, sizeof(sa_nl)) == -1) {
    std::cerr << "Error: Failed to bind netlink socket." << std::endl;
    close(nl_sock);
    return false;  
  }

  // tell the kernel to start sending us events
  if(!subscribe_to_events(true)) {
    std::cerr << "Error: Failed to subscribe to process events." << std::endl;
    close(nl_sock);
    return false;
  }

  std::cout << "[+] Netlink socket initialized and subscribed." << std::endl;
  return true;
}

bool NetlinkCollector::subscribe_to_events(bool enable) {
  char buffer[1024];
  memset(buffer, 0, sizeof(buffer));

  // setup the Netlink Message Header
  struct nlmsghdr *nl_hdr = (struct nlmsghdr *)buffer;
  nl_hdr->nlmsg_len = NLMSG_LENGTH(sizeof(struct cn_msg) + sizeof(enum proc_cn_mcast_op));
  nl_hdr->nlmsg_pid = getpid();
  nl_hdr->nlmsg_type = NLMSG_DONE;

  // setup the Connector Message Header (points right after the Netlink header)
  struct cn_msg *cn_hdr = (struct cn_msg *)NLMSG_DATA(nl_hdr);
  cn_hdr->id.idx = CN_IDX_PROC;
  cn_hdr->id.val = CN_VAL_PROC;
  cn_hdr->len = sizeof(enum proc_cn_mcast_op);

  // setup the Payload (points into the flexible array 'data[]' of cn_msg)
  enum proc_cn_mcast_op *op = (enum proc_cn_mcast_op *)cn_hdr->data;
  *op = enable ? PROC_CN_MCAST_LISTEN : PROC_CN_MCAST_IGNORE;

  if(send(nl_sock, buffer, nl_hdr->nlmsg_len, 0) == -1) {
    return false;
  }
  return true;
}

void NetlinkCollector::poll_events() {
  std::ios_base::sync_with_stdio(false);
  std::cin.tie(NULL);  

  running = true;
  char buffer[4096];
  std::cout << "[*] Listening for FORK, EXEC, and EXIT events..." << std::endl;;
  while(running) {
    int recv_len = recv(nl_sock, buffer, sizeof(buffer), 0);
    if(recv_len <= 0) continue;

    //parse the netlink messaege header
    struct nlmsghdr* nlh = (struct nlmsghdr*)buffer;
    while(NLMSG_OK(nlh, recv_len)) {
      if(nlh->nlmsg_type == NLMSG_ERROR || nlh->nlmsg_type == NLMSG_NOOP) {
        nlh = NLMSG_NEXT(nlh, recv_len);
        continue;      
      }

      // extract the connector message and process event
      struct cn_msg* cn = (struct cn_msg*)NLMSG_DATA(nlh);
      struct proc_event* ev = (struct proc_event*)cn -> data;
      switch (ev->what) {
        case PROC_EVENT_FORK:
          std::cout << "[FORK] Parent PID: " << ev->event_data.fork.parent_pid 
                    << " -> Child PID: " << ev->event_data.fork.child_pid << std::endl;
          break;
        case PROC_EVENT_EXEC:
          std::cout << "[EXEC] PID: " << ev->event_data.exec.process_pid << std::endl;
          break;
        case PROC_EVENT_EXIT:
          std::cout << "[EXIT] PID: " << ev->event_data.exit.process_pid 
                    << " (Exit code: " << ev->event_data.exit.exit_code << ")" << std::endl;
          break;
      }
      nlh = NLMSG_NEXT(nlh, recv_len);
    }
  }
}

void NetlinkCollector::stop() {
  if(running) {
    running = false;
    subscribe_to_events(false);
    if(nl_sock != -1) {
      close(nl_sock);
      nl_sock = -1;
    }
  }
}



// #include "netlink_collector.h"
// #include <iostream>
// #include <cstring>
// #include <unistd.h>
// #include <sys/socket.h>
// #include <linux/netlink.h>
// #include <linux/connector.h>
// #include <linux/cn_proc.h>
// #include <cerrno>
// #include <fstream>
// #include <string>
// #include <map>

// // Local cache to remember process names by their PID
// static std::map<int, std::string> pid_cache;

// // Helper to grab the human-readable name of a process
// std::string get_process_name(int pid) {
//     std::string path = "/proc/" + std::to_string(pid) + "/comm";
//     std::ifstream comm_file(path);
//     std::string name = "unknown";
//     if (comm_file.is_open()) {
//         std::getline(comm_file, name);
//     }
//     return name;
// }

// NetlinkCollector::NetlinkCollector(): nl_sock(-1), running(false) {}

// NetlinkCollector::~NetlinkCollector() {
//   stop();
// }

// bool NetlinkCollector::init() {
//   // Create the netlink socket
//   nl_sock = socket(PF_NETLINK, SOCK_DGRAM, NETLINK_CONNECTOR);
//   if(nl_sock == -1) {
//     std::cerr << "Error: Failed to create netlink socket." << std::endl;
//     return false;
//   }

//   // Increase the socket receive buffer to 8MB to prevent dropped packets
//   int rcvbuf = 8 * 1024 * 1024; 
//   if (setsockopt(nl_sock, SOL_SOCKET, SO_RCVBUF, &rcvbuf, sizeof(rcvbuf)) == -1) {
//     std::cerr << "Warning: Failed to increase socket receive buffer." << std::endl;
//   }

//   // Bind the socket
//   struct sockaddr_nl sa_nl;
//   memset(&sa_nl, 0, sizeof(sa_nl));
//   sa_nl.nl_family = AF_NETLINK;
//   sa_nl.nl_groups = CN_IDX_PROC;
//   sa_nl.nl_pid = getpid();
//   if(bind(nl_sock, (struct sockaddr*)&sa_nl, sizeof(sa_nl)) == -1) {
//     std::cerr << "Error: Failed to bind netlink socket." << std::endl;
//     close(nl_sock);
//     return false;  
//   }

//   // Tell the kernel to start sending us events
//   if(!subscribe_to_events(true)) {
//     std::cerr << "Error: Failed to subscribe to process events." << std::endl;
//     close(nl_sock);
//     return false;
//   }

//   std::cout << "[+] Netlink socket initialized and subscribed." << std::endl;
//   return true;
// }

// bool NetlinkCollector::subscribe_to_events(bool enable) {
//   char buffer[1024];
//   memset(buffer, 0, sizeof(buffer));

//   struct nlmsghdr *nl_hdr = (struct nlmsghdr *)buffer;
//   nl_hdr->nlmsg_len = NLMSG_LENGTH(sizeof(struct cn_msg) + sizeof(enum proc_cn_mcast_op));
//   nl_hdr->nlmsg_pid = getpid();
//   nl_hdr->nlmsg_type = NLMSG_DONE;

//   struct cn_msg *cn_hdr = (struct cn_msg *)NLMSG_DATA(nl_hdr);
//   cn_hdr->id.idx = CN_IDX_PROC;
//   cn_hdr->id.val = CN_VAL_PROC;
//   cn_hdr->len = sizeof(enum proc_cn_mcast_op);

//   enum proc_cn_mcast_op *op = (enum proc_cn_mcast_op *)cn_hdr->data;
//   *op = enable ? PROC_CN_MCAST_LISTEN : PROC_CN_MCAST_IGNORE;

//   if(send(nl_sock, buffer, nl_hdr->nlmsg_len, 0) == -1) {
//     return false;
//   }
//   return true;
// }

// void NetlinkCollector::poll_events() {
//   std::ios_base::sync_with_stdio(false);
//   std::cin.tie(NULL);  
  
//   running = true;
//   char buffer[4096];
//   std::cout << "[*] Listening for FORK, EXEC, and EXIT events..." << std::endl;
  
//   while(running) {
//     int recv_len = recv(nl_sock, buffer, sizeof(buffer), 0);
    
//     if(recv_len < 0) {
//       if (errno == ENOBUFS) {
//         std::cerr << "\n[!] WARNING: Netlink buffer overflow. Events were dropped!" << std::endl;
//       } else if (errno == EINTR) {
//         continue; 
//       } else {
//         std::cerr << "Error receiving from netlink socket." << std::endl;
//       }
//       continue;
//     }
//     if(recv_len == 0) continue;

//     struct nlmsghdr* nlh = (struct nlmsghdr*)buffer;
//     while(NLMSG_OK(nlh, recv_len)) {
//       if(nlh->nlmsg_type == NLMSG_ERROR || nlh->nlmsg_type == NLMSG_NOOP) {
//         nlh = NLMSG_NEXT(nlh, recv_len);
//         continue;      
//       }

//       struct cn_msg* cn = (struct cn_msg*)NLMSG_DATA(nlh);
//       struct proc_event* ev = (struct proc_event*)cn->data;
      
//       switch (ev->what) {
//         case PROC_EVENT_FORK: {
//           int p_pid = ev->event_data.fork.parent_pid;
//           int c_pid = ev->event_data.fork.child_pid;

//           // If the parent isn't tracked yet, find its name from /proc
//           if (pid_cache.find(p_pid) == pid_cache.end()) {
//               pid_cache[p_pid] = get_process_name(p_pid);
//           }
          
//           // A fork is a clone, so the child inherits the parent's current name
//           std::string p_name = pid_cache[p_pid];
//           pid_cache[c_pid] = p_name; 

//           std::cout << "[FORK] Parent: " << p_name 
//                     << " (" << p_pid << ") -> "
//                     << "Child PID: " << c_pid << std::endl;
//           break;
//         }
//         case PROC_EVENT_EXEC: {
//           int e_pid = ev->event_data.exec.process_pid;
          
//           // Introduce a 2ms delay so WSL/Kernel can finalize writing to /proc/PID/comm
//           usleep(2000); 
          
//           // Get the newly executed binary name and update our tracking cache
//           std::string e_name = get_process_name(e_pid);
//           pid_cache[e_pid] = e_name; 

//           std::cout << "[EXEC] Process: " << e_name 
//                     << " (" << e_pid << ")" << std::endl;
//           break;
//         }
//         case PROC_EVENT_EXIT: {
//           int x_pid = ev->event_data.exit.process_pid;
//           std::string x_name = "unknown";

//           // Pull the name from our cache because /proc/PID/comm is already gone!
//           if (pid_cache.find(x_pid) != pid_cache.end()) {
//               x_name = pid_cache[x_pid];
//               pid_cache.erase(x_pid); // Clean up memory
//           } else {
//               x_name = get_process_name(x_pid); // Fallback
//           }

//           std::cout << "[EXIT] Process: " << x_name 
//                     << " (" << x_pid  
//                     << ", Exit code: " << ev->event_data.exit.exit_code << ")" << std::endl;
//           break;
//         }
//       }
//       nlh = NLMSG_NEXT(nlh, recv_len);
//     }
//   }
// }

// void NetlinkCollector::stop() {
//   if(running) {
//     running = false;
//     subscribe_to_events(false);
//     if(nl_sock != -1) {
//       close(nl_sock);
//       nl_sock = -1;
//     }
//   }
// }