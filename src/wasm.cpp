/*
  Fairy-Stockfish, a UCI chess variant playing engine derived from Stockfish
  Copyright (C) 2018-2022 Fabian Fichter

  Fairy-Stockfish is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.

  Fairy-Stockfish is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// Input for the WebAssembly build, where there is no terminal. The page sends commands to
// uci_command(), and the engine reads them from std::cin as usual. Since main() has its own
// thread there, it can wait for the next command. See Makefile_wasm.

#include <condition_variable>
#include <deque>
#include <iostream>
#include <mutex>
#include <streambuf>
#include <string>

#include <emscripten.h>

namespace {

class CommandBuffer: public std::streambuf {
   public:
    CommandBuffer() { std::cin.rdbuf(this); }

    void add(const std::string& command) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            commands.push_back(command + "\n");
        }
        added.notify_one();
    }

   protected:
    int_type underflow() override {
        std::unique_lock<std::mutex> lock(mutex);
        added.wait(lock, [this] { return !commands.empty(); });
        current = std::move(commands.front());
        commands.pop_front();
        setg(&current[0], &current[0], &current[0] + current.size());
        return traits_type::to_int_type(current[0]);
    }

   private:
    std::mutex              mutex;
    std::condition_variable added;
    std::deque<std::string> commands;
    std::string             current;
} buffer;

}  // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void uci_command(const char* command) { buffer.add(command); }
