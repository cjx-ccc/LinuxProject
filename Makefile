# 编译器设置
CXX = g++
CXXFLAGS = -std=c++11 -Wall -O2 -pthread
# 头文件路径
INCLUDES = -I./include
# 链接库：pthread + sqlite3
LDFLAGS = -pthread -lsqlite3

# 目标程序
TARGET = bin/data_gateway
# 源文件目录
SRCDIR = src
# 源文件列表
SRCS = $(wildcard $(SRCDIR)/*.cpp)
# 目标文件目录
OBJDIR = obj
OBJS = $(patsubst $(SRCDIR)/%.cpp, $(OBJDIR)/%.o, $(SRCS))

# 默认编译目标
all: $(TARGET)

# 链接生成可执行文件
$(TARGET): $(OBJS)
	@mkdir -p bin conf log data obj
	$(CXX) $(OBJS) -o $@ $(LDFLAGS)
	@echo "编译完成！可执行文件：$(TARGET)"

# 编译源文件
$(OBJDIR)/%.o: $(SRCDIR)/%.cpp
	@mkdir -p $(OBJDIR)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

# 清理编译产物
clean:
	rm -rf $(OBJDIR) bin
	@echo "清理完成"

# 调试版本（带调试信息，无优化）
debug: CXXFLAGS += -g -O0 -DDEBUG
debug: $(TARGET)

# 安装到系统
install: $(TARGET)
	cp $(TARGET) /usr/local/bin/
	cp -n conf/gateway.ini /etc/data_gateway.ini
	@echo "安装完成！可执行文件：/usr/local/bin/data_gateway，配置文件：/etc/data_gateway.ini"

# 卸载
uninstall:
	rm -f /usr/local/bin/data_gateway
	rm -f /etc/data_gateway.ini
	@echo "卸载完成"

.PHONY: all clean debug install uninstall