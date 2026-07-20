#include "fei/blocking_queue.hpp"

#include <iostream>
#include <thread>
#include <vector>

int main() {
  fei::BlockingQueue<int> queue(1);
  std::vector<int> received;
  std::thread producer([&] { queue.push(7); queue.push(9); queue.close(); });
  while (const auto value = queue.pop()) received.push_back(*value);
  producer.join();
  if (received != std::vector<int>{7, 9} || queue.peak_depth() != 1) return 1;
  std::cout << "queue test passed\n";
  return 0;
}
