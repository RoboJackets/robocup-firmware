# C -> C++ Conversion

CubeMX does not support generating C++ files so instead you must hook a separate C++ program into the control flow. These steps are specific for a FreeRTOS project however are losely applicable to any project.

>I will be using control as an example for this so file and function names will vary for your use case. You can see it [here](/../control/) as an example

## 1. Create your C++ entry point

Create two new files `Core/Src/<filename>.cpp` and `Core/Inc/<filename>.hpp`.

Inside `control.hpp`:

```cpp
#ifndef CONTROL_MAIN_HPP
#define CONTROL_MAIN_HPP

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Main CPP hook
 * Treat this as the main program file and manage all task and device initialization here
 */
void control_init(void);

#ifdef __cplusplus
}
#endif

#endif
```
>If you want to do this with a non-FreeRTOS project you can just make this function your main and have an infinite while loop inside it (note that you will have to set it up in `main.c` instead of the later instructions).

Inside `control.cpp`:

```cpp
#include "control.hpp"
#include "main.h"

#include "FreeRTOS.h"
#include "task.h"

// Demo count test
static void TaskTEST(void* pvParameters) {
    uint32_t count = 0;
    for (;;) {
        count++;
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

extern "C" void control_init(void) {
    // Initialize peripherals, start tasks, etc
}
```

>Most important features are the `extern "C"` protection for the entry point function and the `static` on C++ functions to avoid conflicts with C files. You should not need these protections on files outside this entry point (maybe).


## 2. Tie your entry point to the existing project

Inside `Core/Src/freertos.c`:

Include your entry point:

```cpp
/* USER CODE BEGIN Includes */
#include "control.hpp"
/* USER CODE END Includes */
```

Define the entry point as a function:

```cpp
/* USER CODE BEGIN FunctionPrototypes */
void control_init(void);
/* USER CODE END FunctionPrototypes */
```

Trigger your entry point:

```cpp
/* USER CODE BEGIN Init */
  control_init();
/* USER CODE END Init */
```
If not used, destroy the default `StartDefaultTask`:

```cpp
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN StartDefaultTask */
  
  // This task is not needed so immediately free memory
  vTaskDelete(NULL);

  for(;;)
  {
    // Unused
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
  /* USER CODE END StartDefaultTask */
}
```
>For a non-FreeRTOS project you will follow a similar process just in `main.c` instead to instead hook to a new main in your cpp file.

## 3. Configure the CMakeLists.txt

Add C++ Compiler:

```cmake
# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
```

Add C++ language support:

```cmake
# Enable CMake support for ASM and C languages
enable_language(C CXX ASM)
```

Add your entry point as a source file:

```cmake
# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here
    Core/Src/control.cpp
)
```

Remove incorrect lib dependents for C++ as well:

```cmake
# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)
list(REMOVE_ITEM CMAKE_CXX_IMPLICIT_LINK_LIBRARIES ob)
```

Disable C++ exceptions to save flash and prevent incorrect errors:

```cmake
target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti -fno-threadsafe-statics>
)
```

## Additional Notes

For any further questions consult AI it will probably do a better job of explaining than I could.

If you are going to be using dynamically allocated memory for some reason you need to overwrite new and delete in C++ for FreeRTOS, once against just ask AI.