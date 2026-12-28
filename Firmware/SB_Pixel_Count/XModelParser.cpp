#include "XModelParser.h"

#include <string.h>

#define MAX_NUMBER 0xFFFFFF  // numbers are held here instead of overflowing

static bool isSpace(char c) {
  return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

XModelParser::XModelParser(uint16_t (*xy)[2], uint16_t maxNodes)
  : xy_(xy), maxNodes_(maxNodes) {
  resetModel();
}

void XModelParser::resetModel() {
  for (uint16_t i = 0; i < maxNodes_; i++) {
    xy_[i][0] = NO_PIXEL;
    xy_[i][1] = NO_PIXEL;
  }
  maxNode_ = 0;
  minRow_ = minCol_ = MAX_NUMBER;
  maxRow_ = maxCol_ = 0;
}

void XModelParser::fail(const char *msg) {
  if (error_ == nullptr) error_ = msg;
  state_ = State::DONE;
}

// Longer tokens are cut off, which is fine: they can't match anything here.
void XModelParser::addToToken(char c) {
  if (tokenLen_ < sizeof(token_) - 1) token_[tokenLen_++] = c;
  token_[tokenLen_] = '\0';
}

bool XModelParser::feed(char c) {
  switch (state_) {
    case State::TEXT:
      if (c == '<') {
        state_ = State::TAG_START;
        tokenLen_ = 0;
        token_[0] = '\0';
      }
      break;

    case State::TAG_START:
      if (c == '/' || c == '?') {
        state_ = State::SKIP_TAG;
        break;
      }
      state_ = State::TAG_NAME;
      // fall through
    case State::TAG_NAME:
      if (isSpace(c) || c == '>' || c == '/') {
        const bool oldFormat = strcmp(token_, "custommodel") == 0;
        isModelTag_ = oldFormat || strcmp(token_, "model") == 0;
        isCustom_ = oldFormat;
        haveCompressed_ = false;
        state_ = State::IN_TAG;
        if (c == '>') endTag();
      } else {
        addToToken(c);
        if (strcmp(token_, "!--") == 0) {
          dashes_ = 0;
          state_ = State::COMMENT;
        }
      }
      break;

    case State::SKIP_TAG:
      if (c == '>') state_ = State::TEXT;
      break;

    case State::COMMENT:
      if (c == '>' && dashes_ >= 2) {
        state_ = State::TEXT;
      } else if (c != '-') {
        dashes_ = 0;
      } else if (dashes_ < 2) {
        dashes_++;
      }
      break;

    case State::IN_TAG:
      if (c == '>') {
        endTag();
      } else if (!isSpace(c) && c != '/') {
        tokenLen_ = 0;
        addToToken(c);
        state_ = State::ATTR_NAME;
      }
      break;

    case State::ATTR_NAME:
      if (c == '=') {
        state_ = State::ATTR_VALUE_START;
      } else if (c == '>') {
        endTag();
      } else if (!isSpace(c)) {
        addToToken(c);
      }
      break;

    case State::ATTR_VALUE_START:
      if (c == '"' || c == '\'') {
        quote_ = c;
        startAttribute();
      } else if (!isSpace(c)) {
        fail("Bad model file");
      }
      break;

    case State::ATTR_VALUE:
      if (c == quote_) {
        endAttribute();
      } else if (grid_ != Grid::NONE) {
        gridChar(c);
      } else if (isDisplayAs_) {
        addToToken(c);
      }
      break;

    case State::DONE:
      break;
  }
  return state_ != State::DONE;
}

void XModelParser::startAttribute() {
  isDisplayAs_ = isModelTag_ && strcmp(token_, "DisplayAs") == 0;
  grid_ = Grid::NONE;
  if (isModelTag_ && strcmp(token_, "CustomModelCompressed") == 0) {
    grid_ = Grid::COMPRESSED;
  } else if (isModelTag_ && strcmp(token_, "CustomModel") == 0 && !haveCompressed_) {
    grid_ = Grid::PLAIN;
  }
  tokenLen_ = 0;
  token_[0] = '\0';
  haveDigits_ = false;
  negative_ = false;
  number_ = 0;
  row_ = 0;
  col_ = 0;
  fieldCount_ = 0;
  entryValid_ = true;
  state_ = State::ATTR_VALUE;
}

void XModelParser::endAttribute() {
  state_ = State::IN_TAG;
  if (isDisplayAs_ && strcmp(token_, "Custom") == 0) isCustom_ = true;
  if (grid_ != Grid::NONE) {
    endNumber();
    if (grid_ == Grid::COMPRESSED) endCompressedEntry();
  }
}

void XModelParser::endTag() {
  state_ = State::TEXT;
  if (!isModelTag_) return;
  if (isCustom_) {
    state_ = State::DONE;  // the first custom model in the file is used
  } else {
    resetModel();          // some other model type, keep looking
  }
}

void XModelParser::gridChar(char c) {
  if (grid_ == Grid::COMPRESSED && !haveCompressed_) {
    // The compressed grid wins over a plain one that came before it.
    haveCompressed_ = true;
    resetModel();
  }
  if (c >= '0' && c <= '9') {
    haveDigits_ = true;
    if (number_ < MAX_NUMBER) number_ = number_ * 10 + (c - '0');
    if (number_ > MAX_NUMBER) number_ = MAX_NUMBER;
  } else if (c == '-' && !haveDigits_) {
    negative_ = true;
  } else if (c == ',') {
    endNumber();
    col_++;
  } else if (c == ';') {
    endNumber();
    if (grid_ == Grid::COMPRESSED) endCompressedEntry();
    row_++;
    col_ = 0;
  } else if (c == '|' && grid_ == Grid::PLAIN) {
    // Next layer of a 3D model: flatten to a front view.
    endNumber();
    row_ = 0;
    col_ = 0;
  } else if (!isSpace(c)) {
    fail("Bad grid data");
  }
}

void XModelParser::endNumber() {
  if (haveDigits_) {
    if (grid_ == Grid::COMPRESSED) {
      if (fieldCount_ < 4) fields_[fieldCount_] = number_;
      if (fieldCount_ < 5) fieldCount_++;
      if (negative_) entryValid_ = false;
    } else if (!negative_) {
      addCell(number_, row_, col_);
    }
  }
  haveDigits_ = false;
  negative_ = false;
  number_ = 0;
}

void XModelParser::endCompressedEntry() {
  if (entryValid_ && (fieldCount_ == 3 || fieldCount_ == 4)) {
    addCell(fields_[0], fields_[1], fields_[2]);
  }
  fieldCount_ = 0;
  entryValid_ = true;
}

void XModelParser::addCell(uint32_t node, uint32_t row, uint32_t col) {
  if (node == 0) return;
  if (node >= NO_PIXEL || row >= NO_PIXEL || col >= NO_PIXEL) {
    fail("Model is too large");
    return;
  }
  if (node > maxNode_) maxNode_ = node;
  if (row < minRow_) minRow_ = row;
  if (row > maxRow_) maxRow_ = row;
  if (col < minCol_) minCol_ = col;
  if (col > maxCol_) maxCol_ = col;
  // A node drawn in several cells is one pixel: use its first cell.
  if (node <= maxNodes_ && xy_[node - 1][0] == NO_PIXEL) {
    xy_[node - 1][0] = col;
    xy_[node - 1][1] = row;
  }
}

const char *XModelParser::finish(TestModel &model) {
  if (error_ != nullptr) return error_;
  if (state_ == State::TEXT) return "Not a custom model";
  if (state_ != State::DONE) return "File is incomplete";
  if (maxNode_ == 0) return "Model has no nodes";

  // Crop to the used part of the grid so the bars span the prop.
  for (uint16_t i = 0; i < maxNodes_; i++) {
    if (xy_[i][0] == NO_PIXEL) continue;
    xy_[i][0] -= minCol_;
    xy_[i][1] -= minRow_;
  }
  model.nodeCount = maxNode_;
  model.width = maxCol_ - minCol_ + 1;
  model.height = maxRow_ - minRow_ + 1;
  model.xy = xy_;
  return nullptr;
}
