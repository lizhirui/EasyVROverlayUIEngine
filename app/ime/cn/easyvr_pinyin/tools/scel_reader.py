import struct
from dictionary_entry import normalize_code, validate_entry

class scel_reader:
    PINYIN_OFFSET = 0x1540
    WORD_OFFSET_MAP = {0x44: 0x2628, 0x45: 0x26C4}
    HEADER_PREFIX = b"\x40\x15\x00\x00"
    HEADER_SUFFIX = b"\x43\x53\x01\x01\x00\x00\x00"

    def __init__(self, data):
        self.data = data
        self.offset = 0
        self.limit = len(data)

    def read_byte(self, count):
        if (count < 0) or (count > (self.limit - self.offset)):
            raise ValueError("Truncated SCEL field at byte " + str(self.offset))

        start = self.offset
        self.offset += count
        return self.data[start: self.offset]

    def read_uint16(self):
        return struct.unpack("<H", self.read_byte(2))[0]

    def read_utf16(self, count):
        if (count == 0) or ((count % 2) != 0):
            raise ValueError("SCEL UTF-16 byte length must be positive and even at byte " + str(self.offset))

        try:
            return self.read_byte(count).decode("utf-16-le")
        except UnicodeDecodeError as error:
            raise ValueError("Invalid SCEL UTF-16 at byte " + str(self.offset - count)) from error

    def read_pinyin_map(self, word_offset):
        self.offset = self.PINYIN_OFFSET
        self.limit = word_offset
        self.read_byte(4)
        result = {}

        while self.offset < self.limit:
            index = self.read_uint16()
            spelling = self.read_utf16(self.read_uint16())
            code = normalize_code(spelling)

            if (" " in code) or (index in result):
                raise ValueError("SCEL pinyin table contains an invalid syllable or duplicate index")

            result[index] = code

            if spelling == "zuo":
                return result

        raise ValueError("SCEL pinyin table is missing its final zuo syllable")

    def read_entry_list(self):
        if ((len(self.data) < 12) or (self.data[: 4] != self.HEADER_PREFIX) or (self.data[5: 12] != self.HEADER_SUFFIX)):
            raise ValueError("Invalid SCEL header")

        word_offset = self.WORD_OFFSET_MAP.get(self.data[4])

        if (word_offset is None) or (len(self.data) < word_offset):
            raise ValueError("Unsupported or truncated SCEL variant")

        pinyin_map = self.read_pinyin_map(word_offset)
        self.offset = word_offset
        self.limit = len(self.data)
        result = []

        while self.offset < self.limit:
            word_count = self.read_uint16()
            pinyin_byte_count = self.read_uint16()

            if (word_count == 0) or (pinyin_byte_count == 0) or ((pinyin_byte_count % 2) != 0):
                raise ValueError("Invalid SCEL homophone count or pinyin-index byte length")

            index_data = self.read_byte(pinyin_byte_count)
            code_list = []

            for (index,) in struct.iter_unpack("<H", index_data):
                if index not in pinyin_map:
                    raise ValueError("SCEL word references an unknown pinyin index: " + str(index))

                code_list.append(pinyin_map[index])

            code = " ".join(code_list)

            for _ in range(word_count):
                word = self.read_utf16(self.read_uint16())
                extension_count = self.read_uint16()

                if extension_count < 2:
                    raise ValueError("SCEL extension is missing its frequency field")

                extension_data = self.read_byte(extension_count)
                weight = struct.unpack_from("<H", extension_data)[0]
                result.append(validate_entry(word, code, weight))

        if not result:
            raise ValueError("SCEL contains no dictionary entry")

        return result