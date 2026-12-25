// The interface of the WebAssembly build: see Makefile_wasm. Commands that are sent before
// the engine has started wait for it.
{
  const listeners = [];
  Module["arguments"] = Module["arguments"] || []; // and not those of Node.js
  Module["print"] = (line) => {
    for (const listener of listeners.slice()) listener(line);
  };
  Module["addMessageListener"] = (listener) => {
    listeners.push(listener);
  };
  Module["removeMessageListener"] = (listener) => {
    const index = listeners.indexOf(listener);
    if (index >= 0) listeners.splice(index, 1);
  };
  Module["postMessage"] = (command) => {
    Module["ccall"]("uci_command", null, ["string"], [command]);
  };
}
