// Tiny animated GIF encoder (indexed colour, LZW), enough to record the simulator output.
#ifndef SIM_GIFWRITER_h
#define SIM_GIFWRITER_h

#include <algorithm>
#include <cstdio>
#include <cstdint>
#include <vector>
#include <unordered_map>

class GifWriter
{
public:
	// palette: up to 256 RGB888 colours. scale: integer pixel zoom. transparent: palette index or -1
	bool Open(const char* path, int width, int height, int scale, const std::vector<uint32_t>& palette, int transparent = -1)
	{
		_transparent = transparent;
		_f = fopen(path, "wb");
		if (!_f) return false;
		_w = width * scale; _h = height * scale; _scale = scale; _srcW = width;
		_bits = 1;
		while ((1 << _bits) < (int)palette.size()) _bits++;

		fwrite("GIF89a", 1, 6, _f);
		u16(_w); u16(_h);
		put(0xF0 | (_bits - 1)); put(0); put(0);
		for (int i = 0; i < (1 << _bits); i++)
		{
			uint32_t c = i < (int)palette.size() ? palette[i] : 0;
			put((c >> 16) & 0xFF); put((c >> 8) & 0xFF); put(c & 0xFF);
		}
		// Loop forever
		put(0x21); put(0xFF); put(11); fwrite("NETSCAPE2.0", 1, 11, _f); put(3); put(1); u16(0); put(0);
		return true;
	}

	// indices: width * height palette indices. delay in hundredths of a second.
	// Only the rectangle that changed since the previous frame is stored, which keeps long GIFs small.
	// A pixel cannot go back to transparent that way: when that happens the previous frame is written with
	// "restore to background" disposal (its rectangle is cleared) and this one redraws that rectangle too.
	// That is why each frame is written when the next one arrives.
	void AddFrame(const std::vector<uint8_t>& indices, int delayCs)
	{
		const int srcH = (int)indices.size() / _srcW;
		Rect r = { 0, 0, _srcW - 1, srcH - 1 };
		if (_hasPending)
		{
			r = { _srcW, srcH, -1, -1 };
			bool clears = false;
			for (int y = 0; y < srcH; y++)
				for (int x = 0; x < _srcW; x++)
				{
					const uint8_t now = indices[y * _srcW + x], before = _pending[y * _srcW + x];
					if (now == before) continue;
					r.Add(x, y);
					if (now == _transparent) clears = true;
				}
			if (r.x1 < 0) r = { 0, 0, 0, 0 };   // nothing changed: one unchanged pixel
			if (clears)
			{
				_pendingDispose = true;
				r.Add(_pendingRect.x0, _pendingRect.y0);
				r.Add(_pendingRect.x1, _pendingRect.y1);
			}
			WritePending();
		}
		_pending = indices;
		_pendingRect = r;
		_pendingDelay = delayCs;
		_pendingDispose = false;
		_hasPending = true;
	}

	void Close()
	{
		if (!_f) return;
		if (_hasPending) WritePending();
		put(0x3B);
		fclose(_f);
		_f = nullptr;
	}

	~GifWriter() { Close(); }

private:
	FILE* _f = nullptr;
	int _w = 0, _h = 0, _scale = 1, _srcW = 0, _bits = 1;
	int _transparent = -1;
	struct Rect
	{
		int x0, y0, x1, y1;
		void Add(int x, int y)
		{
			x0 = std::min(x0, x); x1 = std::max(x1, x);
			y0 = std::min(y0, y); y1 = std::max(y1, y);
		}
	};

	std::vector<uint8_t> _pending;
	Rect _pendingRect = {};
	int _pendingDelay = 0;
	bool _pendingDispose = false;
	bool _hasPending = false;

	std::vector<uint8_t> _block;
	uint32_t _acc = 0;
	int _accBits = 0;

	void WritePending()
	{
		_hasPending = false;
		const Rect& r = _pendingRect;
		const int fx = r.x0 * _scale, fy = r.y0 * _scale;
		const int fw = (r.x1 - r.x0 + 1) * _scale, fh = (r.y1 - r.y0 + 1) * _scale;

		// Graphic control: disposal 1 (keep) or 2 (restore to background), transparency flag
		const int disposal = _pendingDispose ? 2 : 1;
		put(0x21); put(0xF9); put(4); put((disposal << 2) | (_transparent >= 0 ? 1 : 0)); u16(_pendingDelay);
		put(_transparent >= 0 ? _transparent : 0); put(0);
		put(0x2C); u16(fx); u16(fy); u16(fw); u16(fh); put(0);

		std::vector<uint8_t> px(fw * fh);
		for (int y = 0; y < fh; y++)
			for (int x = 0; x < fw; x++)
				px[y * fw + x] = _pending[((fy + y) / _scale) * _srcW + (fx + x) / _scale];

		int minCode = _bits < 2 ? 2 : _bits;
		put(minCode);
		Lzw(px, minCode);
		put(0);
	}

	void put(int b) { fputc(b & 0xFF, _f); }
	void u16(int v) { put(v & 0xFF); put((v >> 8) & 0xFF); }

	void emit(int code, int size)
	{
		_acc |= (uint32_t)code << _accBits;
		_accBits += size;
		while (_accBits >= 8)
		{
			byte(_acc & 0xFF);
			_acc >>= 8;
			_accBits -= 8;
		}
	}

	void byte(uint8_t b)
	{
		_block.push_back(b);
		if (_block.size() == 255) flushBlock();
	}

	void flushBlock()
	{
		if (_block.empty()) return;
		put((int)_block.size());
		fwrite(_block.data(), 1, _block.size(), _f);
		_block.clear();
	}

	void Lzw(const std::vector<uint8_t>& px, int minCode)
	{
		const int clear = 1 << minCode, eoi = clear + 1;
		int codeSize = minCode + 1, next = eoi + 1;
		std::unordered_map<uint32_t, int> dict;

		emit(clear, codeSize);
		int prefix = px[0];
		for (size_t i = 1; i < px.size(); i++)
		{
			uint8_t c = px[i];
			uint32_t key = ((uint32_t)prefix << 8) | c;
			auto it = dict.find(key);
			if (it != dict.end()) { prefix = it->second; continue; }

			emit(prefix, codeSize);
			if (next < 4096)
			{
				dict[key] = next++;
				if (next > (1 << codeSize) && codeSize < 12) codeSize++;
			}
			else
			{
				emit(clear, codeSize);
				dict.clear();
				codeSize = minCode + 1;
				next = eoi + 1;
			}
			prefix = c;
		}
		emit(prefix, codeSize);
		emit(eoi, codeSize);
		if (_accBits > 0) { byte(_acc & 0xFF); _acc = 0; _accBits = 0; }
		flushBlock();
	}
};

#endif
