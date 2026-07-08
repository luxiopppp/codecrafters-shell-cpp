#include <iostream>
#include <string>

void error_message(std::string command) {
  std::cout << command << ": command not found" << std::endl;
}

int main() {
  // Flush after every std::cout / std:cerr
  std::cout << std::unitbuf;
  std::cerr << std::unitbuf;

  // TODO: Uncomment the code below to pass the first stage
  std::cout << "$ ";

  std::string command;
  std::cin >> command;

  error_message(command);
}
