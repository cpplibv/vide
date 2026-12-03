# Known issues

- The XML parser (RapidXML) is recursive: deeply nested input can overflow the stack before loading starts. JSON
  parses iteratively
- Deferred values bypass proxy archives: `serializeDeferments()` serializes them through the underlying archive, past
  the proxy's own `process_as` overloads (a redacting proxy writes a deferred value unredacted). The proxy sees only
  the `DeferredData` tag; capturing the proxy in the deferment would dangle once the proxy is gone
