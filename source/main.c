/**
 * @file main.c
 * @brief Simple nx hombebrew app to understand nxlib
 * @details This file contain some explanations of how to use nxlib. Could have a bunch of errors.
 * 
 * @author
 * 
 * @version 1.0
 */

// Para empezar, este programa se comporta como cualquier programa en C, pero adaptado a nintendo switch.
// Se divide en varias partes:
// 	1. Mostrar por consola (Equivalente a mostrar por consola en linux) console*
// 	2. Inicialización y lectura de periféricos (en este caso joycon, pro controller, etc.) *Pad* *Npad*
//	3. Bucle aplicación principal while(appletMainLoop()), las aplicaciones en switch se les conoce como applets.
//
// No todas las partes son obligatorias, a continuación lo que hace cada parte exactamente, y que pasa si se quita.
//	1. Si no se inicializa, simplemente la pantalla se queda en negro, no pasa nada.
//	2. Si no se inicializa, no se puede usar periféricos, aunque estén conectados a la videoconsola
//	3. Si no existe, se finaliza la ejecución, Horizon OS lo detecta y muestra un error, que no significa que la aplicación haya finalizado incorrectamente, simplemente que ha finalizado su ejecución.

#include <stdio.h>
#include <string.h>

#include <switch.h>

#include <curl/curl.h>
#include <jansson.h>

#define KEY_LEN 39

#define BUFFER_SIZE 123136 // 60 resultados, 2048 bytes por resultado, 256 bytes adicionales para status, error code, etc. 60 * 2048 + 256 = 123136 bytes

const char *STATUS_OK = "OK";
const char BASE_URL[] = "https://maps.googleapis.com/maps/api/place/nearbysearch/json?location=%s&radius=%s&type=%s&key=%s";
const char LOCATION[] = "37.87119630107923,-122.25545582141635";
const char RADIUS[] = "2000";
const char TYPE[] = "university";
const char* API_KEY_FILE = "API.txt";
const char* USERAGENT = "switch-maps/1.0.0";

struct write_result {
	char *data; // Puntero a donde están los datos exactamente
	int pos; // Cantidad de datos escrita real, es la posición de lo "lleno" que está el buffer que tenemos
};

Result allocateMemory(char **);
Result getUrlLen(size_t *);
Result readAPIKey(char[KEY_LEN+1]);
Result buildUrl(char*, size_t);
Result fetchUrl(char*, struct write_result *);
static size_t write_response(void*, size_t, size_t, void*);
Result initCurl(CURL**);
Result setupRequest(CURL*, char*, struct write_result *);
Result sendRequest(CURL*);
Result deInitCurl(CURL**);
Result parseJSON(char*);

Result allocateMemory(char **bufferPtr){
	*bufferPtr = malloc(BUFFER_SIZE);

	if (!*bufferPtr)
		return MAKERESULT(300, 3);

	return 0;
}

Result getUrlLen(size_t *size) {
	Result rc;
	char key[KEY_LEN+1];
	
	rc = readAPIKey(key);

	if (R_FAILED(rc))
		return MAKERESULT(300,3);
	
	*size = (size_t)snprintf(NULL, 0, BASE_URL, LOCATION, RADIUS, TYPE, key);

	return 0;
}

/**
 * @brief Reads the API key from a file to the char array.
 * @param key API key array.
 */
Result readAPIKey(char key[KEY_LEN+1]) {
	FILE* API_key_file = fopen(API_KEY_FILE,"r");

	if (API_key_file == NULL){
		printf("Error");
		return MAKERESULT(300, 1);
	}
	size_t readedBytes = fread(key, 1, KEY_LEN, API_key_file);
	
	fclose(API_key_file);

	if (readedBytes != KEY_LEN)
		return MAKERESULT(300, 2);
	
	key[KEY_LEN] = '\0';
	
	return 0;
}

/**
 * @brief Builds the URL with all the params.
 * @param url Char array to store the URL.
 * @param maxSize Max size of the URL.
 */
Result buildUrl(char* url, size_t maxSize) {
	char key[KEY_LEN+1];
	Result rc = 0;
	
	rc = readAPIKey(key);

	if (R_FAILED(rc))
		return rc;

	int written = snprintf(url, maxSize, BASE_URL, LOCATION, RADIUS, TYPE, key);
	
	// If something bigger or equals than maxSize were written, the \0 wouldn't have any space to fit in, so overflow.
	if (written < 0 || (size_t)written >= maxSize)
		return MAKERESULT(300, 3);

	return 0;
}

Result fetchUrl(char *url, struct write_result *write_result){
	Result rc = 0;
	CURL *curl = NULL;
	
	if (R_SUCCEEDED(rc)) rc = initCurl(&curl);
	
	if (R_SUCCEEDED(rc)) rc = setupRequest(curl, url, write_result);	
	
	if (R_SUCCEEDED(rc)) rc = sendRequest(curl);
	
	deInitCurl(&curl);

	// en la última posición a la actualmente con datos pongo un fin de cadena de texto
	return rc;
}

/**
 * @brief Llamado por CURLOPT_WRITEFUNCTION, necesita una función con la siguiente estructura, que la usará para saber como guardar el stream de datos de la petición GET. El puntero de stream se pasa con CURLOPT_WRITEDATA.
 * 	  Esta función será ejecutada diversas veces por curl, ya que los bloques de información irán llegando poco a poco y se irá guardando poco a poco esa info.
 * @param prt 
 * @param size Tamaño de la info que ha llegado.
 * @param nmemb Número de miembros que existen.
 * @param stream
 */
static size_t write_response(void *ptr, size_t size, size_t nmemb, void *stream) {
	// ptr
	// size: Me llegan char, por tanto 1 byte, pero puede que me lleguen varios.
	// nmemb: Me ha llegado 4 pedazos de información, pero no se que tamaño tiene esa información.
	// 	Por tanto los multiplico y así se cuanta información ha llegado. Igual que en fread para los ficheros binarios, de hecho se puede incluir fread aquí.
	
	// Este es nuestro "fichero" para fread. Por eso es un stream al igual que en fread un fichero de texto o por ejemplo stdout. Pero un stream casteado a mi struct para que sepa que hay que guardar en ese puntero.
	struct write_result *result = (struct write_result *)stream;
	// Tamaño total de aquello que quiero escribir en la memoria.
	size_t real_size = size * nmemb;

	// Verifico que lo actualmente escrito (pos) sumado a el tamaño de lo que voy a escribir ahora, sea mas pequeño (entre) que mi buffer. Le resto uno al tamaño de buffer porque se empieza a contar desde 0.
	if (result->pos + real_size >= BUFFER_SIZE - 1) {
	       	fprintf(stderr, "error: too small buffer\n");
       		printf("error: too small buffer\n");
		return 0;
	}
	
	// Copia la suma de data y pos 
	memcpy(result->data + result->pos, ptr, real_size); 
	// Actualizo la cantidad de datos escrita para la próxima ejecución.
	result->pos += real_size;

	// Devuelvo el puntero a la última parte de memoria que se ha usado.
	return real_size;
}

Result initCurl(CURL **curl){
	CURLcode result;

	result = curl_global_init(CURL_GLOBAL_DEFAULT);
	
	if (result != CURLE_OK)
		return MAKERESULT(300, 3);

	*curl = curl_easy_init();
	
	if (!*curl)
		return MAKERESULT(300, 3);

	return 0;
}

Result setupRequest(CURL *curl, char *url, struct write_result *write_result){
	printf("%s", url);
	curl_easy_setopt(curl, CURLOPT_URL, url);

	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_response);

	curl_easy_setopt(curl, CURLOPT_WRITEDATA, write_result);

	curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        
	curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);

	curl_easy_setopt(curl, CURLOPT_USERAGENT, USERAGENT);

	return 0;
}

Result sendRequest(CURL *curl){
	CURLcode result;

	result = curl_easy_perform(curl);
	
	if (result != CURLE_OK){
		return MAKERESULT(300, 3);
	}

	return 0;
}

Result deInitCurl(CURL **curl){
	curl_easy_cleanup(*curl);
	curl_global_cleanup();
	
	return 0;
}

Result parseJSON(char *jsonPtr){
	Result rc = 0;
	const char *statusCode;
	json_t *root = NULL, *status = NULL;
	json_error_t error;

	root = json_loads(jsonPtr, 0, &error);
	
	free(jsonPtr);
	
	status = json_object_get(root, "status");
	statusCode = json_string_value(status);
	
	if (strcmp(statusCode, STATUS_OK) != 0) {
		rc = MAKERESULT(300,3);
	}

	if (R_SUCCEEDED(rc)) {
		json_t *results = NULL, *data = NULL, *name = NULL;
		
		results = json_object_get(root, "results");
		size_t arraySize = json_array_size(results);
		
		for (size_t i = 0; i < arraySize; ++i) {
			data = json_array_get(results, i);
			name = json_object_get(data, "name");
			printf("Name: %s\n", json_string_value(name));
		}
	}

	consoleUpdate(NULL);
	
	json_decref(root);

	return rc;
}

int main(int argc, char* argv[]){
	// Inicializo la consola (consola de equivalente a TTY)
	// https://switchbrew.github.io/libnx/pad_8h.html#a20154d9a7a8652d8f2e9266977a350e6
	consoleInit(NULL);
	
	// Inicialido los periféricos, joycon, pro controller, etc.
	// Inicializo un mando de forma standard (pro controller, joycon modo portatil, joycon inalámbricamente juntos, joycon separados en horizontal.
	// https://switchbrew.github.io/libnx/hid_8h.html#ac7f6fa6f6a0c61d2aa539e73877f9f41
	padConfigureInput(1, HidNpadStyleSet_NpadStandard); 
	
	// Variable para guardar el estado del mando.
	// https://switchbrew.github.io/libnx/structPadState.html
	PadState pad;
	// Inicializa el mando por defecto para un jugador.
	// https://switchbrew.github.io/libnx/pad_8h.html#aeab499a427353c607ddb16591ff044d6
	padInitializeDefault(&pad);
	
	// Crea una comunicación. Inicializa un socket, es decir una conexión o tubería para que en este caso la switch se pueda comunicar con internet
	// No hay documentación, solo código fuente.
	socketInitializeDefault();
	printf("Socket initialized.\n");
	consoleUpdate(NULL);
	//=======================
	//=======================
	Result rc = 0;
	
	// Le digo al compilador que voy a guardar un puntero y ese puntero apuntará a un char o secuencia de char.
	// Le asigno NULL para forzar que limpie esa memoria RAM y que no contenga basura (wild pointer), apuntando a nada (0, ningún sitio válido, pero seguro)
	// Me guardará la dirección de memoria de la secuencia de char del json recibido.
	// bufferPtr contiene el puntero en el que está el buffer que se acaba de generar.
	char *bufferPtr = NULL;
	size_t urlSize = 0;
	struct write_result write_result;
	
	if (R_SUCCEEDED(rc)) rc = allocateMemory(&bufferPtr);

	if (R_SUCCEEDED(rc)) {
		write_result.data = bufferPtr;
		write_result.pos = 0;
		rc = getUrlLen(&urlSize);
	}

	char url[urlSize];

	if (R_SUCCEEDED(rc)) {
		urlSize += 1;
		rc = buildUrl(url, urlSize);
		printf("Request: %s\n", url);
	}
	
	if (R_SUCCEEDED(rc)) rc = fetchUrl(url, &write_result);


	bufferPtr[write_result.pos] = '\0';
	
	if (R_SUCCEEDED(rc)) rc = parseJSON(bufferPtr);	
	
	//===================
	//===================
	
	// Inicio de nuestro código
	// Fin de nuestro código
	

	// Si no tenemos este bucle la aplicación se cierra.
	// Horizon OS muestra que ha habido un fallo, pero no es así.
	// Ha finalizado correctamente pero no reconoce actividades que hagan una cosa y se cierren por su cuenta, por defecto da error.
	//
	// Verifica el estado del applet.
	// https://switchbrew.github.io/libnx/applet_8h.html#a7ed640e5f4a81ed3960c763fdc1521c5
	while (appletMainLoop()) {

		// Actualiza el estado del periférico que se le pasa por dirección.
		// https://switchbrew.github.io/libnx/pad_8h.html#a2a6935137ba9e553897206beb8ce237e
		padUpdate(&pad);

		// Variable para guardar la tecla que se ha presionado. Es un natural de 64 bytes.
		// https://switchbrew.github.io/libnx/types_8h.html
		//
		// Lee el estado de los botones que están presionados.
		// https://switchbrew.github.io/libnx/pad_8h.html#ae05dcdb99e94339d334eb1b52bf9fae5
		u64 kDown = padGetButtonsDown(&pad);
		
		// Verifica si el botón presionado coincide con el botón +
		if (kDown & HidNpadButton_Plus) {
			// En caso afirmativo, sale al homebrew menu.
			// Aunque parezca que break no es correcto, si es correcto.
			break;
		}
		
		// Actualiza la pantalla para reflejar los cambios
		// https://switchbrew.github.io/libnx/console_8h.html#a794ce951e8494348596902cf2d7df0bf
		consoleUpdate(NULL);
	}

	socketExit();

	// Sale de la consola, liberando memoria. En el caso de que no salgamos, Horizon OS mataría por su cuenta aquello que no usamos cuando cerremos la aplicación.
	// https://switchbrew.github.io/libnx/console_8h.html#a19f5241173feabf57680aedb05bbfdbf
	consoleExit(NULL);

	// Devolvemos rc para saber el resultado de salida.
	return rc;
}
