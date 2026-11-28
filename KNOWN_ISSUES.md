
# Known Issues:
- The XML parser (RapidXML) is recursive: deeply nested input can overflow the stack before loading starts.
  JSON parses iteratively
