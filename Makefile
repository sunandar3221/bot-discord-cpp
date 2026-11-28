CXX ?= g++
CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter

INCLUDE_DIRS = -Iinclude $(if $(wildcard deps/include),-Ideps/include,)
LIB_DIRS = $(if $(wildcard deps/lib),-Ldeps/lib,)
RPATH_FLAGS = $(if $(wildcard deps/lib),-Wl,-rpath-link,deps/lib -Wl,--disable-new-dtags -Wl,-rpath,'$$ORIGIN/deps/lib',)
SSL_LIBS = $(if $(wildcard deps/lib/libssl.so.3),-l:libssl.so.3 -l:libcrypto.so.3,-lssl -lcrypto)
LDFLAGS = $(RPATH_FLAGS) -ldpp $(SSL_LIBS) -lpthread

SRCS = src/main.cpp \
       src/config.cpp \
       src/database.cpp \
       src/commands/utility_commands.cpp \
       src/commands/moderation_commands.cpp \
       src/commands/economy_commands.cpp \
       src/commands/game_commands.cpp \
       src/commands/verification_commands.cpp \
       src/events/message_events.cpp \
       src/events/guild_events.cpp \
       src/events/interaction_events.cpp \
       src/web/oauth_server.cpp

OBJS = $(patsubst src/%.cpp, build/%.o, $(SRCS))
TARGET = discord_bot

all: check-deps $(TARGET)

check-deps:
	@echo "☕ Ngopi dulu bro, lagi ngecek amunisi di tongkrongan..."
	@if ! command -v $(CXX) >/dev/null 2>&1; then \
		echo "⚠️  Compiler $(CXX) belum nongol nih! Santai, kita install dulu..."; \
		sudo apt-get update && sudo apt-get install -y g++ make; \
	else \
		echo "✅ Compiler $(CXX) ready!"; \
	fi
	@if ! ldconfig -p 2>/dev/null | grep -q "libopus.so.0"; then \
		echo "⚠️  libopus0 belum ada bro, kita sedot bentar..."; \
		sudo apt-get update && sudo apt-get install -y libopus0; \
	else \
		echo "✅ libopus0 ready!"; \
	fi
	@if [ -f "deps/include/dpp/dpp.h" ] && [ -f "deps/lib/libdpp.so" ]; then \
		echo "✅ Amunisi D++ (DPP) udah nangkring di deps/, gaskeun!"; \
	elif [ -f "/usr/include/dpp/dpp.h" ] || [ -f "/usr/local/include/dpp/dpp.h" ]; then \
		echo "✅ D++ (DPP) udah kepasang di sistem, lanjut!"; \
	else \
		echo "📦 Waduh D++ (DPP) belum ada nih bro! Tenang, kita sedot langsung dari server pusat..."; \
		mkdir -p deps/include deps/lib; \
		if command -v curl >/dev/null 2>&1; then \
			curl -fL "https://dl.dpp.dev/latest/linux-x64/deb" -o /tmp/libdpp.deb; \
		elif command -v wget >/dev/null 2>&1; then \
			wget -O /tmp/libdpp.deb "https://dl.dpp.dev/latest/linux-x64/deb"; \
		else \
			echo "🔧 curl/wget kosong, install curl dulu bentar..."; \
			sudo apt-get update && sudo apt-get install -y curl && \
			curl -fL "https://dl.dpp.dev/latest/linux-x64/deb" -o /tmp/libdpp.deb; \
		fi; \
		rm -rf /tmp/dpp_extract && mkdir -p /tmp/dpp_extract; \
		dpkg-deb -x /tmp/libdpp.deb /tmp/dpp_extract; \
		cp -r /tmp/dpp_extract/usr/include/* deps/include/ 2>/dev/null || true; \
		cp -r /tmp/dpp_extract/usr/lib/* deps/lib/ 2>/dev/null || true; \
		rm -rf /tmp/libdpp.deb /tmp/dpp_extract; \
		echo "🎉 Mantap jiwa! D++ (DPP) berhasil disedot ke deps/!"; \
	fi
	@if [ ! -f "deps/lib/libssl.so.3" ] && [ ! -f "/usr/include/openssl/ssl.h" ]; then \
		echo "⚠️  OpenSSL dev belum ada nih, kita pasang libssl-dev dulu..."; \
		sudo apt-get update && sudo apt-get install -y libssl-dev; \
	else \
		echo "✅ OpenSSL aman terkendali!"; \
	fi

$(TARGET): $(OBJS)
	@echo "🔗 Lagi nyambungin kabel-kabel $(TARGET)..."
	$(CXX) $(OBJS) $(LIB_DIRS) $(LDFLAGS) -o $(TARGET)
	@echo "🔥 GACOR BRO! Build kelar tanpa drama. Gas nyalain botnya: ./$(TARGET) (atau 'make run')"

build/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	@echo "🔨 Lagi ngeracik $<..."
	$(CXX) $(CXXFLAGS) $(INCLUDE_DIRS) -c $< -o $@

run: all
	@echo "🚀 Gaspol nyalain bot tongkrongan..."
	./$(TARGET)

clean:
	@rm -rf build $(TARGET)
	@echo "🧹 Beres bro! File sampah build udah disapu bersih."

.PHONY: all check-deps run clean
