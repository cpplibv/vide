
# Known Issues:
- Some of the documentation is out-of-date, and still points to cereal
- The XML parser (RapidXML) is recursive: deeply nested input can overflow the stack before loading starts.
  JSON parses iteratively
