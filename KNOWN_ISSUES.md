
# Known Issues:
- The XML parser (RapidXML) is recursive: deeply nested input can overflow the stack before loading starts.
  JSON parses iteratively
- Deferred values bypass proxy archives: `defer()` through a proxy leaves the value with the underlying archive,
  so `serializeDeferments()` serializes it past the proxy's own `process_as` overloads (a redacting proxy writes a
  deferred value unredacted). The proxy does see the `DeferredData` tag. Capturing the proxy in the deferment
  instead would leave a dangling reference when the proxy is gone before the deferments run
