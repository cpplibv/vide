#pragma once


namespace vide { // --------------------------------------------------------------------------------

class BinaryOutputArchive;
class BinaryInputArchive;

class PortableBinaryOutputArchive;
class PortableBinaryInputArchive;

class JSONOutputArchive;
class JSONInputArchive;

class XMLOutputArchive;
class XMLInputArchive;

template <typename CRTP, typename Ar>
struct ProxyArchive;

} // namespace vide ---------------------------------------------------------------------------------
