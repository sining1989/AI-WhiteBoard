::                         多语言批处理文件

echo off

cd ..

echo.
echo.
echo =================================================================
echo =                     多语言批处理程序                          =
echo =================================================================
echo.
echo.

del lang.pro
echo.
echo.

echo 1、更新或生成语言工程文件lang.pro
qmake -project -o lang.pro
echo.
echo.

echo 2、编辑语言工程文件lang.pro
echo CODECFORTR = System >> lang.pro
echo CODECFORSRC = System >> lang.pro
echo.
echo.

echo 3、更新语言翻译ts文件
pause
E:\\Qt\\Qt5.9.5\\5.9.5\\msvc2017_64\\bin\\lupdate lang.pro
echo.
echo.

echo 4、编辑语言翻译ts文件
pause 
linguist resources/i18n/whiteboard_en.ts resources/i18n/whiteboard_zh.ts 
echo.
echo.

echo 5、编译语言翻译ts文件生成qm文件
pause
lrelease lang.pro
echo.
echo.

echo 6、拷贝qm文件到language目录下
pause
cd resources/i18n
move *.qm  ../resources/qm
cd ..
echo.
echo.

del lang.pro

echo 操作完成
echo.
echo.

pause