# switch-maps

A simple homebrew app for NX to understand the usage of nxlib, jansson and curl.    

This app connects to the nearby search API and searches any place type in a certain radius and around certain cordinates.  
Up to 60 results, due to limitations of the API.  


## Download

The latest release is available from the [releases](https://github.com/androrho/switch-maps/releases/latest) page.  

## Usage

Create a file called `API.txt` in the same folder containing the `.nro`.  
Paste your nearby search API key.  
Run switch-maps in your NX.  

## Building

Clone [this](https://github.com/androrho/switch-maps) repo.  
Install the following [pacman packages](https://devkitpro.org/wiki/devkitPro_pacman):
- `switch-dev`
- `switch-jansson`
- `switch-curl`
Run `make` in the project's root directory.  

## Licensing

This software is licensed under the terms of the MIT license.
You can find a copy of the license in the [LICENSE file](LICENSE)
