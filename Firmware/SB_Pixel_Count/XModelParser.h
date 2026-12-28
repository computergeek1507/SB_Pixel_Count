// Streaming reader for xLights custom models (.xmodel). It takes the file one
// character at a time, so the file never has to fit in RAM. Gives the same
// result as Firmware/tools/xmodel2header.py.
#pragma once

#include <stdint.h>
#include "TestModel.h"

class XModelParser {
public:
  // Node positions are written to xy, which must hold maxNodes entries. Nodes
  // past maxNodes are counted but not stored.
  XModelParser(uint16_t (*xy)[2], uint16_t maxNodes);

  // Returns false once no more input is needed (model complete, or an error).
  bool feed(char c);

  // Call after the last feed(). Fills in everything but model.name. Returns
  // nullptr on success, otherwise a message that fits one OLED line.
  const char *finish(TestModel &model);

private:
  enum class State { TEXT, TAG_START, TAG_NAME, SKIP_TAG, COMMENT, IN_TAG,
                     ATTR_NAME, ATTR_VALUE_START, ATTR_VALUE, DONE };
  enum class Grid { NONE, PLAIN, COMPRESSED };

  void resetModel();
  void addToToken(char c);
  void startAttribute();
  void endAttribute();
  void endTag();
  void gridChar(char c);
  void endNumber();
  void endCompressedEntry();
  void addCell(uint32_t node, uint32_t row, uint32_t col);
  void fail(const char *msg);

  uint16_t (*xy_)[2];
  const uint16_t maxNodes_;

  State state_ = State::TEXT;
  char token_[24];             // tag name, attribute name or DisplayAs value
  uint8_t tokenLen_ = 0;
  char quote_ = '"';
  uint8_t dashes_ = 0;         // trailing dashes seen in a comment

  bool isModelTag_ = false;    // inside <model> or <custommodel>
  bool isCustom_ = false;
  bool isDisplayAs_ = false;   // current attribute
  Grid grid_ = Grid::NONE;     // current attribute
  bool haveCompressed_ = false;

  bool haveDigits_ = false;
  bool negative_ = false;
  uint32_t number_ = 0;
  uint32_t row_ = 0;
  uint32_t col_ = 0;
  uint32_t fields_[4];         // compressed entry: node, row, column, layer
  uint8_t fieldCount_ = 0;
  bool entryValid_ = true;

  uint32_t maxNode_ = 0;
  uint32_t minRow_, maxRow_, minCol_, maxCol_;

  const char *error_ = nullptr;
};
