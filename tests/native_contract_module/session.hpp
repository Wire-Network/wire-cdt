#pragma once

/// A class of a separately compiled library with a member called abort.
class session {
 public:
   void abort();
   bool aborted() const { return was_aborted; }

 private:
   bool was_aborted = false;
};
