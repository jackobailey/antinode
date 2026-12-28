/* What is kept on this computer for every song: people's own kits, a file each, and how the window was last set. */
#pragma once
#include "../engine/json.h"
#include <atomic>
#include <string>
namespace antinode {
class Store {
 public:
  static Store &one();
  std::string folder;                                                 /* the tests put their own here */
  Json kits();                                                        /* a list of { id, name, at, kit } */
  bool save(const Json &r); bool remove(const std::string &id);
  Json look(); void keepLook(const Json &);
  std::atomic<int> changes{ 1 };                                      /* goes up with every change, so that every open window can tell */
 private:
  Store(); std::string pathOf(const std::string &id, const std::string &name);
};
}
