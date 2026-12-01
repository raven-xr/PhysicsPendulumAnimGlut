#include <stdio.h>
#include <stdbool.h>
#include <math.h>
#include <glut.h>



#define PI 3.141592653589793

#define MAX_TRAIL 500000

#define BLACK (Color){ 0.0, 0.0, 0.0 }
#define DARKGRAY (Color){ 0.15, 0.15, 0.15 }
#define GRAY (Color){ 0.502, 0.502, 0.502 }
#define DARKTEAL (Color){ 0.0, 0.25, 0.25 }
#define CRIMSON (Color){ 0.863, 0.078, 0.235 }



// Структура двумерного вектора
typedef struct Vector2 {
	double x;
	double y;
} Vector2;

// Структура цвета
typedef struct Color {
	GLdouble r;
	GLdouble g;
	GLdouble b;
} Color;



// Параметры программы
const char NAME[] = "Animation"; // название программы

const unsigned int DELTA_TIME = 16; // дельтатайм, мс (>= frametime)
const double SCALE = 300.0; // масштаб, пкс/м
const double SEGMENT = 20.0; // расстояние между рисками на осях, см

const int WINDOW_WIDTH = 1280; // ширина окна, пкс
const int WINDOW_HEIGHT = 720; // высота окна, пкс

const Vector2 ORIGIN = { 0.0, 0.0 }; // начало координат, м
const Vector2 ANCHOR = { 0.5, 1.0 }; // координаты точки подвеса, м

Vector2 trail[MAX_TRAIL]; // массив точек, в которых был груз (для отрисовки графика)
int last_idx = 0; // индекс последней точки
bool trail_overflow = false; // переполнен ли массив?

// Параметры физической модели
const double m = 0.5; // масса груза, кг
const double g = 9.8; // ускорение свободного падения, м/с^2

Vector2 velocity = { 0.0, 0.0 }; // скорость груза, м/с
Vector2 position; // положение груза, м (впервые определяется в main())

unsigned int time = 0; // время, прошедшее в симуляции, мс

const double phi = PI / 3; // отклонение груза от исходного положения, рад

const double R = 0.25; // длина растянужтой (сжатой) пружны, м
const double R0 = 0.5; // длина пружины в покое, м
const double k = 150.0; // жёсткость пружины, Н/м

const double b = 0.47; // коэффицент сопротивления среды при малых скоростях, кг/с



// Функции векторной математики
Vector2 vector2_add(Vector2 vector_1, Vector2 vector_2) {
	return (Vector2){ vector_1.x + vector_2.x, vector_1.y + vector_2.y };
}

Vector2 vector2_subtract(Vector2 vector_1, Vector2 vector_2) {
	return (Vector2) { vector_1.x - vector_2.x, vector_1.y - vector_2.y };
}

Vector2 vector2_scale(Vector2 vector, double scale) {
	return (Vector2){ vector.x * scale, vector.y * scale };
}

double vector2_length(Vector2 vector) {
	return sqrt(pow(vector.x, 2.0) + pow(vector.y, 2.0));
}

Vector2 vector2_normalize(Vector2 vector) {
	return vector2_scale(vector, 1.0 / vector2_length(vector));
}



// Функции отрисовки фигур
void draw_line_v(Vector2 start_pos, Vector2 end_pos, float thickness, Color color) {
	glColor3d(color.r, color.g, color.b);
	glLineWidth(thickness);

	glBegin(GL_LINES);
	glVertex2d(start_pos.x, start_pos.y);
	glVertex2d(end_pos.x, end_pos.y);
	glEnd();
}

void draw_circle_v(Vector2 position, double radius, Color color, int N) {
	glColor3d(color.r, color.g, color.b); // устанавливаем цвет отрисовки

	glBegin(GL_POLYGON); // рисуем многоугольник
	for (int i = 0; i < N; i++) {
		glVertex2d(position.x + radius * cos(2 * PI * i / N), position.y + radius * sin(2 * PI * i / N));
	}
	glEnd();
}

void draw_text_v(Vector2 position, void* font, const char* string) {
	glRasterPos2d(position.x, position.y);
	while (*string) {
		glutBitmapCharacter(font, *string++);
	}
	glFinish();
}



// Основные функции программы
void set_coordinate_system(void) {
	Vector2 x_left = { -WINDOW_WIDTH / 2.0, 0.0 }; // координаты левой вершины оси OX
	Vector2 x_right = { WINDOW_WIDTH / 2.0, 0.0 }; // координаты правой вершины оси OX
	Vector2 y_down = { 0.0, -WINDOW_HEIGHT / 2.0 }; // координаты верхней вершины оси OY
	Vector2 y_top = { 0.0, WINDOW_HEIGHT / 2.0 }; // координаты нижней вершины оси OY 

	draw_line_v(x_left, x_right, 1.0f, GRAY); // отрисовка оси OX
	draw_line_v(y_down, y_top, 1.0f, GRAY); // отрисовка оси OY

	double segment_length = SCALE / 100.0 * SEGMENT; // расстояние между рисками, пкс
	
	// Отрисовка рисок на оси OX
	double leftmost_mark = (int)(x_left.x / segment_length) * segment_length; // расположение самой левой риски на оси OX
	double rightmost_mark = (int)(x_right.x / segment_length) * segment_length; // расположение самой правой риски на оси OX
	for (double i = leftmost_mark; i <= rightmost_mark; i += segment_length) { 
		if (i == ORIGIN.x) continue; // не рисовать риску на начале координат
		if (fabs(WINDOW_WIDTH / 2 - i) < segment_length / 2) continue; // расстояние до края окна должно быть не менее половины длины риски

		Vector2 start_pos = { i, 6.0 }; // координаты верхней вершины риски
		Vector2 end_pos = { i, -6.0 }; // координаты нижней вершины риски
		draw_line_v(start_pos, end_pos, 1.0f, GRAY); // отрисовка риски
		
		char str_value[64]; // строка, куда будет сохранена кордината риски, см
		snprintf(str_value, 64, "%.0f", i / segment_length * SEGMENT); // перевод координаты риски из пкс в см
		draw_text_v((Vector2){ i - 6.0, -18.0 }, GLUT_BITMAP_TIMES_ROMAN_10, str_value); // подписывание риски
	}
	
	// Отрисовка рисок на оси OY
	double topmost_mark = (int)(y_top.y / segment_length) * segment_length; // расположение самой верхней риски на оси OY
	double downmost_mark = (int)(y_down.y / segment_length) * segment_length; // расположение самой нижней риски на оси OY
	for (double i = downmost_mark; i <= topmost_mark; i += segment_length) {
		if (i == ORIGIN.y) continue; // не рисовать риску на начале координат
		if (fabs(WINDOW_HEIGHT / 2 - i) < segment_length / 2) continue; // расстояние до края окна должно быть не менее половины длины риски

		Vector2 start_pos = { -6.0, i }; // координаты левой вершины риски
		Vector2 end_pos = { 6.0, i }; // координаты правой вершины риски
		draw_line_v(start_pos, end_pos, 1.0f, GRAY); // отрисовка риски

		char str_value[64]; // строка, куда будет сохранена кордината риски, см
		snprintf(str_value, 64, "%.0f", i / SCALE * 100); // перевод координаты риски из пкс в см
		draw_text_v((Vector2){ 14.0, i - 3.0 }, GLUT_BITMAP_TIMES_ROMAN_10, str_value); // подписывание риски

		draw_text_v(vector2_add(x_right, (Vector2){ -70.0, 20.0 }), GLUT_BITMAP_TIMES_ROMAN_24, "x, cm"); // подписывание оси OX
		draw_text_v(vector2_add(y_top, (Vector2){ -70.0, -25.0 }), GLUT_BITMAP_TIMES_ROMAN_24, "y, cm"); // подписывание оси OY
	}
}

void set_pendulum(void) {
	draw_circle_v(vector2_scale(ANCHOR, SCALE), 9.0, DARKTEAL, 16); // точка подвеса
	draw_circle_v(vector2_scale(position, SCALE), 15.0, DARKGRAY, 32); // груз
	draw_line_v(vector2_scale(ANCHOR, SCALE), vector2_scale(position, SCALE), 2.0f, BLACK); // пружина (изображается в виде линии)
}

void draw_time(void) {
	Vector2 topleft_corner = { -620.0, 320.0 };
	char time_str[32];
	snprintf(time_str, 32, "T = %.3f s", time / 1000.0);
	draw_text_v(topleft_corner, GLUT_BITMAP_TIMES_ROMAN_24, time_str);
}

void draw_trail(void) {
	glBegin(GL_LINE_STRIP);
	glColor3d(CRIMSON.r, CRIMSON.g, CRIMSON.b);
	for (int i = 0; i <= last_idx; i++) {
		Vector2 dot = trail[i];
		glVertex2d(dot.x * SCALE, dot.y * SCALE);
	}
	glEnd();
}

void record_trail(void) {
	if ((last_idx == MAX_TRAIL - 1) & (!trail_overflow)) { // если массив точек только что переполнился
		trail_overflow = true; // переключить состояние trail_overflow на true
		printf("TrailOverflow: Increase the MAX_TRAIL to keep drawing the graph"); // вывести сообщение в консоль
	}
	if (trail_overflow) return; // прерывание функции при переполнении массива

	Vector2 dot = position; // точка текущего местоположения, пкс
	if (vector2_length(vector2_subtract(dot, trail[last_idx])) * SCALE >= 1.0) { // если расстояние между текущей и предыдущей точкой больше или равно 1 пикселю (оптимизация), то записываем эту точку
		last_idx++;
		trail[last_idx] = dot;
	}
}

void display(void) {
	glClear(GL_COLOR_BUFFER_BIT); // очищаем цветовой буфер

	record_trail(); // записываем текущее положение груза для отрисовки графика движения маятника
	draw_trail(); // отрисовка следа груза, то есть графика движения маятника

	set_coordinate_system(); // устанавливаем систему координат
	set_pendulum(); // устанавливаем маятник
	draw_time(); // показываем прошедшее в симуляции время

	glutSwapBuffers(); // переключаем буфер
}

void physics_process(int value) {
	Vector2 spring = vector2_subtract(position, ANCHOR); // координаты вектора, соединяющего точку подвеса с грузом
	Vector2 spring_dir = vector2_normalize(spring); // единичная направляющая пружины
	double len = vector2_length(spring); // длина пружины
	
	Vector2 gravity = { 0.0, -m * g }; // сила тяжести: F = mg
	Vector2 spring_force = vector2_scale(spring_dir, -k * (len - R0)); // сила упругости: F = -kx (закон Гука)
	Vector2 damping = vector2_scale(velocity, -b); // сила сопротивления среды (затухания колебаний): F = -bv

	Vector2 total_force = vector2_add(vector2_add(gravity, spring_force), damping); // равнодействующая сила: F = F1 + F2 + ... + Fn
	Vector2 acceleration = vector2_scale(total_force, 1.0 / m); // ускорение: a = F/m (второй закон Ньютона)

	velocity = vector2_add(velocity, vector2_scale(acceleration, DELTA_TIME / 1000.0)); // изменение скорости: v = v0 + at
	position = vector2_add(position, vector2_scale(velocity, DELTA_TIME / 1000.0)); // изменение положения: x(t) = x0 + vxt, y(t) = y0 + vyt

	time += DELTA_TIME; // увеличиваем значение, прошедшего в симуляции времени
	glutPostRedisplay(); // запрашиваем перерисовку
	glutTimerFunc(DELTA_TIME, physics_process, value); // повторный запуск физики
}

int main(int argc, char** argv) {
	position = vector2_add(ANCHOR, (Vector2){ R * sin(phi), -R * cos(phi) }); // исходное положение груза после растяжения/сжатия пружины и отклонения маятника
	trail[0] = position; // запоминаем это положение

	glutInit(&argc, argv);
	glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);

	glutInitWindowSize(WINDOW_WIDTH, WINDOW_HEIGHT);
	glutInitWindowPosition(360, 360);

	glutCreateWindow(NAME);
	glClearColor(0.78f, 0.78f, 0.78f, 1.0f); // цвет, которым очищается буфер перед отрисовкой

	glutDisplayFunc(display); // регистрация функции отрисовки
	glutTimerFunc(DELTA_TIME, physics_process, 0); // запуск физики
	
	// устанавливаем систему координат: от -640.0 до 640.0 по оси OX; от -360.0 до 360.0 по оси OY
	gluOrtho2D(-WINDOW_WIDTH / 2.0, WINDOW_WIDTH / 2.0, - WINDOW_HEIGHT / 2.0, WINDOW_HEIGHT / 2.0);

	glutMainLoop();
	return 0;
}
