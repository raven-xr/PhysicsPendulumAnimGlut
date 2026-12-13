#include <stdio.h>
#include <stdbool.h>
#include <math.h>
#include <glut.h>



#define PI 3.141592653589793
#define E 2.718281828459045

#define MAX_TRAIL 500000 // максимальная длина траектории движения
#define PARAMETERS_ARRAY_SIZE 14 // количество параметров, отображающихся в левом верхнем углу (не менять без изменения функции draw_parameters())

#define BLACK (Color) { 0.0, 0.0, 0.0 }
#define DARKGRAY (Color) { 0.15, 0.15, 0.15 }
#define GRAY (Color) { 0.502, 0.502, 0.502 }
#define DARKTEAL (Color) { 0.0, 0.25, 0.25 }
#define CRIMSON (Color) { 0.863, 0.078, 0.235 }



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
const char NAME[] = "PhysicsPendulumAnimGlut"; // название программы

const unsigned int DELTA_TIME = 17; // дельтатайм, мс

const int WINDOW_WIDTH = 1280; // ширина окна, пкс
const int WINDOW_HEIGHT = 720; // высота окна, пкс

Vector2 trail[MAX_TRAIL]; // массив точек, в которых был груз (для отрисовки графика)
int last_idx = 0; // индекс последней точки
bool trail_overflow = false; // переполнен ли массив?

unsigned int time = 0; // секундомер; время, прошедшее в симуляции, мс

// Параметры визуализации
const Vector2 ANCHOR = { 0.0, 0.0 }; // координаты точки подвеса, м

const double SCALE = 300.0; // масштаб, пкс/м
const double SEGMENT = 20.0; // расстояние между рисками на осях, см

const bool active_target_time = false; // активация целевого времени
const unsigned int target_time = 1000; // целевое время; время, по достижении которого симуляция останавливается, мс

// Параметры физической модели
const double m = 0.5; // масса груза, кг
const double g = 9.8; // ускорение свободного падения, м/с^2

const double phi = PI / 3; // отклонение груза от исходного положения, рад

const double R = 0.25; // длина пружины после растяжения (сжатия), м
const double R0 = 0.5; // собственная длина пружины, м
const double k = 150.0; // жёсткость пружины, Н/м

const double b = 0.47; // коэффицент сопротивления среды при малых скоростях, кг/с

double full_energy; // полная механическая энергия, Дж (впервые вычисляется в main())
double kinetic_energy; // кинетическая энергия, Дж (впервые вычисляется в main())
double potential_energy; // потенциальная энергия, Дж (впервые вычисляется в main())

Vector2 force = { 0.0, 0.0 }; // равнодействующая сила, Н
Vector2 acceleration = { 0.0, 0.0 }; // ускорение, м/с^2
Vector2 velocity = { 0.0, 0.0 }; // скорость груза, м/с
Vector2 position; // положение груза, м (впервые вычисляется в main())



// Функции векторной математики
Vector2 Vector2_add(Vector2 vector_1, Vector2 vector_2) {
	return (Vector2) { vector_1.x + vector_2.x, vector_1.y + vector_2.y };
}

Vector2 Vector2_subtract(Vector2 vector_1, Vector2 vector_2) {
	return (Vector2) { vector_1.x - vector_2.x, vector_1.y - vector_2.y };
}

Vector2 Vector2_scale(Vector2 vector, double scale) {
	return (Vector2) { vector.x * scale, vector.y * scale };
}

double Vector2_length(Vector2 vector) {
	return sqrt(pow(vector.x, 2.0) + pow(vector.y, 2.0));
}

Vector2 Vector2_normalize(Vector2 vector) {
	return Vector2_scale(vector, 1.0 / Vector2_length(vector));
}

double Vector2_angle(Vector2 vector_1, Vector2 vector_2) {
	return acos((vector_1.x * vector_2.x + vector_1.y * vector_2.y) / (sqrt(pow(vector_1.x, 2.0) + pow(vector_1.y, 2.0)) * sqrt(pow(vector_2.x, 2.0) + pow(vector_2.y, 2.0))));
}



// Функции вычисления некоторых величин
Vector2 get_gravity(void) {
	return (Vector2) { 0.0, -m * g }; // сила тяжести: F = mg
}

Vector2 get_spring_force(void) {
	Vector2 spring = Vector2_subtract(position, ANCHOR); // координаты вектора, соединяющего точку подвеса с грузом
	Vector2 spring_dir = Vector2_normalize(spring); // единичная направляющая пружины
	double len = Vector2_length(spring); // длина пружины

	Vector2 spring_force = Vector2_scale(spring_dir, -k * (len - R0)); // сила упругости: F = -kx (закон Гука)
	
	return spring_force;
}

Vector2 get_damping(void) {
	return Vector2_scale(velocity, -b); // сила сопротивления среды (затухания колебаний): F = -bv
}

double get_kinetic_energy(void) {
	double v = Vector2_length(velocity); // скалярное значение скорости
	double E_k = m * pow(v, 2.0) / 2; // кинетическая энергия: E = mv^2/2
	return E_k;
}

double get_potential_energy(void) {
	double y_ravn = ANCHOR.y - R0 - m * g / k; // абсцисса точки равновесия маятника после подвешивания груза в покое
	double h = position.y - y_ravn; // высота, на которой находится груз относительно точки равновесия
	double E_1 = m * g * h; // потенциальная энергия, поднятого над землёй тела: E = mgh

	double len = Vector2_length(Vector2_subtract(position, ANCHOR)); // длина пружины
	double delta_l = R0 - len; // изменение длины
	double E_2 = k * pow(delta_l, 2.0) / 2; // потенциальная энергия упругой деформации: E = kx^2/2
	
	double E_p = E_1 + E_2; // потенциальная энергия: E = mgh + kx^2/2
	return E_p;
}

double get_full_energy(void) {
	return get_kinetic_energy() + get_potential_energy(); // полная механическая энергия: E = E_k + E_p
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
	glColor3d(color.r, color.g, color.b);

	glBegin(GL_POLYGON);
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



// Вспомогательные функции программы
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
		if (i == 0.0) continue; // не рисовать риску на начале координат
		if (fabs(WINDOW_WIDTH / 2 - i) < segment_length / 2) continue; // расстояние до края окна должно быть не менее половины длины риски

		Vector2 start_pos = { i, 6.0 }; // координаты верхней вершины риски
		Vector2 end_pos = { i, -6.0 }; // координаты нижней вершины риски
		draw_line_v(start_pos, end_pos, 1.0f, GRAY); // отрисовка риски
		
		char str_value[64]; // строка, куда будет сохранена кордината риски, см
		snprintf(str_value, 64, "%.0f", i / segment_length * SEGMENT); // перевод координаты риски из пкс в см
		draw_text_v((Vector2) { i - 6.0, -18.0 }, GLUT_BITMAP_TIMES_ROMAN_10, str_value); // подписывание риски
	}
	
	// Отрисовка рисок на оси OY
	double topmost_mark = (int)(y_top.y / segment_length) * segment_length; // расположение самой верхней риски на оси OY
	double downmost_mark = (int)(y_down.y / segment_length) * segment_length; // расположение самой нижней риски на оси OY
	for (double i = downmost_mark; i <= topmost_mark; i += segment_length) {
		if (i == 0.0) continue; // не рисовать риску на начале координат
		if (fabs(WINDOW_HEIGHT / 2 - i) < segment_length / 2) continue; // расстояние до края окна должно быть не менее половины длины риски

		Vector2 start_pos = { -6.0, i }; // координаты левой вершины риски
		Vector2 end_pos = { 6.0, i }; // координаты правой вершины риски
		draw_line_v(start_pos, end_pos, 1.0f, GRAY); // отрисовка риски

		char str_value[64]; // строка, куда будет сохранена кордината риски, см
		snprintf(str_value, 64, "%.0f", i / SCALE * 100); // перевод координаты риски из пкс в см
		draw_text_v((Vector2) { 14.0, i - 3.0 }, GLUT_BITMAP_TIMES_ROMAN_10, str_value); // подписывание риски

		draw_text_v(Vector2_add(x_right, (Vector2) { -70.0, 20.0 }), GLUT_BITMAP_TIMES_ROMAN_24, "x, cm"); // подписывание оси OX
		draw_text_v(Vector2_add(y_top, (Vector2) { -70.0, -25.0 }), GLUT_BITMAP_TIMES_ROMAN_24, "y, cm"); // подписывание оси OY
	}
}

void set_pendulum(void) {
	draw_circle_v(Vector2_scale(ANCHOR, SCALE), 9.0, DARKTEAL, 16); // точка подвеса
	draw_circle_v(Vector2_scale(position, SCALE), 15.0, DARKGRAY, 32); // груз
	draw_line_v(Vector2_scale(ANCHOR, SCALE), Vector2_scale(position, SCALE), 2.0f, BLACK); // пружина (изображается в виде линии)
}

void draw_parameters(void) {
	Vector2 parameters_column = { -620.0, 326.0 }; // колонка с названиями параметров
	Vector2 equal_sign_column = { -580.0, 326.0 }; // колонка со знакам равно
	Vector2 values_sign_column = { -565.0, 326.0 }; // колонка со знаками чисел
	Vector2 values_column = { -550.0, 326.0 }; // колонка с модулями значений параметров

	void* font = GLUT_BITMAP_HELVETICA_18; // указатель на шрифт Helvetica 18
	char* parameters[PARAMETERS_ARRAY_SIZE] = {"E", "E_k", "E_p", "F_x", "F_y", "a_x", "a_y", "v_x", "v_y", "x", "y", "len", "phi", "T"}; // массив названий параметров
	double values[PARAMETERS_ARRAY_SIZE] = { // массив значений параметров
		full_energy,
		kinetic_energy,
		potential_energy,
		force.x,
		force.y,
		acceleration.x,
		acceleration.y,
		velocity.x,
		velocity.x,
		position.x,
		position.y,
		Vector2_length(Vector2_subtract(position, ANCHOR)),
		(position.x < 0 ? -1 : 1) * Vector2_angle((Vector2) { 0.0, -1.0 }, Vector2_subtract(position, ANCHOR)),
		time / 1000.0
	};
	char values_str[PARAMETERS_ARRAY_SIZE][64]; // массив строковых значений модулей параметров
	for (int i = 0; i < PARAMETERS_ARRAY_SIZE; i++) snprintf(values_str[i], 64, "%.3f", fabs(values[i])); // заполняем этот массив

	for (int i = 0; i < PARAMETERS_ARRAY_SIZE; i++) { // отрисовываем
		draw_text_v(Vector2_add(parameters_column, (Vector2) { 0.0, -24.0 * i }), font, parameters[i]);
		draw_text_v(Vector2_add(equal_sign_column, (Vector2) { 0.0, -24.0 * i }), font, "=");
		if (round(values[i] * 1000.0) / 1000.0 < 0.0) draw_text_v(Vector2_add(values_sign_column, (Vector2) { 0.0, -24.0 * i }), font, "-");
		draw_text_v(Vector2_add(values_column, (Vector2) { 0.0, -24.0 * i }), font, values_str[i]);
	}
}

void record_trail(void) {
	if ((last_idx == MAX_TRAIL - 1) & (!trail_overflow)) { // если массив точек только что переполнился
		trail_overflow = true; // переключить состояние trail_overflow на true
		printf("TrailOverflow: Increase the MAX_TRAIL to keep drawing the graph"); // вывести сообщение в консоль
	}
	if (trail_overflow) return; // прерывание функции при переполнении массива

	Vector2 dot = position; // точка текущего местоположения, пкс
	if (Vector2_length(Vector2_subtract(dot, trail[last_idx])) * SCALE >= 1.0) { // если расстояние между текущей и предыдущей точкой больше или равно 1 пикселю (оптимизация), то записываем эту точку
		last_idx++;
		trail[last_idx] = dot;
	}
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



// Функции для тестирования (см. гл. 5 поясн. записки)
void test_1(void) {
	double y0 = ANCHOR.y - R0 - m * g / k;
	double A = R0 + m * g / k - R;
	double beta = b / (2 * m);
	double omega0 = sqrt(k / m);
	double omega = sqrt(pow(omega0, 2.0) - pow(beta, 2.0));

	double y = A * pow(E, -beta * time / 1000.0) * cos(omega * time / 1000.0);
	printf("\tT = %.3f\tExpected: y = %f\t\tReal: y = %f\n", time / 1000.0, y, position.y - y0);
}

void test_2(void) {
	double x0 = ANCHOR.x;
	double A = R * sin(phi);
	double beta = b / (2 * m);
	double l = Vector2_length(Vector2_subtract(position, ANCHOR));
	double omega0 = sqrt(g / l);
	double omega = sqrt(pow(omega0, 2.0) - pow(beta, 2.0));

	double x = A * pow(E, -beta * time / 1000.0) * cos(omega * time / 1000.0);
	printf("\tT = %.3f\tExpected: x = %f\t\tReal: x = %f\n", time / 1000.0, x, position.x - x0);
}

void test_3(void) {
	double E_full = get_full_energy();
	double E_k = get_kinetic_energy();
	double E_p = get_potential_energy();
	printf("\tT = %.3f\tE_full = %.3f\tE_k = %.3f\tE_p = %.3f\n", time / 1000.0, E_full, E_k, E_p);
}



// Основные функции программы
void display(void) {
	glClear(GL_COLOR_BUFFER_BIT); // очищаем цветовой буфер

	draw_trail(); // отрисовка следа груза, то есть графика движения маятника

	set_coordinate_system(); // устанавливаем систему координат
	set_pendulum(); // устанавливаем маятник
	draw_parameters(); // показываем текущие параметры системы

	glutSwapBuffers(); // переключаем буфер
}

void physics_process(int value) {
	if (active_target_time & (time == target_time)) return;
	unsigned int dt = DELTA_TIME;
	if (active_target_time & (time + dt > target_time)) dt = target_time - time; // изменение Delta time, чтобы после текущего вычисления было достигнуто ровно target_time

	Vector2 gravity = get_gravity(); // сила тяжести: F = mg
	Vector2 spring_force = get_spring_force(); // сила упругости: F = -kx (закон Гука)
	Vector2 damping = get_damping(); // сила сопротивления среды (затухания колебаний): F = -bv

	force = Vector2_add(Vector2_add(gravity, spring_force), damping); // равнодействующая сила: F = F1 + F2 + ... + Fn
	acceleration = Vector2_scale(force, 1.0 / m); // ускорение: a = F/m (второй закон Ньютона)

	velocity = Vector2_add(velocity, Vector2_scale(acceleration, dt / 1000.0)); // изменение скорости: v = v0 + at
	position = Vector2_add(position, Vector2_scale(velocity, dt / 1000.0)); // изменение положения: x(t) = x0 + vxt, y(t) = y0 + vyt

	full_energy = get_full_energy(); // обновление значения полной механический энергии
	kinetic_energy = get_kinetic_energy(); // обновление значения кинетической энергии
	potential_energy = get_potential_energy(); // обновление значения потенциальной энергии

	record_trail(); // записываем текущее положение груза для отрисовки графика движения маятника
	time += dt; // увеличиваем значение, прошедшего в симуляции времени
	glutPostRedisplay(); // запрашиваем перерисовку
	glutTimerFunc(DELTA_TIME, physics_process, value); // повторный запуск физики

	//printf("%.3f\t%f\n", time / 1000.0, Vector2_length(Vector2_subtract(position, ANCHOR)));
	//test_1();
	//test_2();
	//test_3();
}

int main(int argc, char** argv) {
	position = Vector2_add(ANCHOR, (Vector2) { R * sin(phi), -R * cos(phi) }); // исходное положение груза после растяжения/сжатия пружины и отклонения маятника
	trail[0] = position; // запоминаем это положение
	full_energy = get_full_energy(); // исходная полная механическая энергия
	kinetic_energy = get_kinetic_energy(); // исходная кинетическая энергия
	potential_energy = get_potential_energy(); // исходная потенциальная энергия

	glutInit(&argc, argv);
	glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);

	glutInitWindowSize(WINDOW_WIDTH, WINDOW_HEIGHT);
	glutInitWindowPosition(360, 180);

	glutCreateWindow(NAME);
	glClearColor(0.78f, 0.78f, 0.78f, 1.0f); // цвет, которым очищается буфер перед отрисовкой

	glutDisplayFunc(display); // регистрация функции отрисовки
	glutTimerFunc(DELTA_TIME, physics_process, 665); // запуск физики
	
	// устанавливаем систему координат: от -640.0 до 640.0 по оси OX; от -360.0 до 360.0 по оси OY
	gluOrtho2D(-WINDOW_WIDTH / 2.0, WINDOW_WIDTH / 2.0, - WINDOW_HEIGHT / 2.0, WINDOW_HEIGHT / 2.0);

	glutMainLoop();
	return 0;
}
