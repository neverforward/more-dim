# 开发
## 服务端
### 调试
```bash
xmake repo -u
xmake f -m debug --target_type=server
xmake
```
### 发行版
```bash
xmake repo -u
xmake f -m release --target_type=server
xmake
```
## 客户端
### 调试
```bash
xmake repo -u
xmake f -m debug --target_type=client
xmake
```

### 发行版
```bash
xmake repo -u
xmake f -m release --target_type=client
xmake
```
